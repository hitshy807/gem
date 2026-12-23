// 시험용 상대역: HSMS-SS (이더넷 SECS 통신). 장비(수신 대기)와 서버(먼저 접속) 양쪽 모두 가능.
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Net;
using System.Net.Sockets;
using System.Threading;

namespace GemDriver
{
    public sealed class HsmsSettings
    {
        public bool Active;                       // false = 장비가 기다림(보통), true = 먼저 접속
        public string Ip = "0.0.0.0";
        public int Port = 5000;
        public ushort DeviceId = 0;
        public bool CheckDeviceId = true;
        public int T3 = 45000, T5 = 10000, T6 = 5000, T7 = 10000, T8 = 5000, LinktestMs = 60000, SendTimeoutMs = 15000;
        public int MaxMessageBytes = 64 * 1024 * 1024;
    }

    public sealed class Message
    {
        public byte[] Header;                     // 10바이트 원본 헤더
        public byte Stream, Function; public bool W; public uint SystemBytes; public Item Body;
        internal HsmsConnection.Link Link;
        public string Name { get { return "S" + Stream + "F" + Function; } }
    }

    public enum LinkState { NotConnected, Connected, Selected }
    public enum FailKind { NotSelected, T3Timeout, Aborted, Rejected, Disconnected }
    public sealed class SecsRequestException : Exception
    {
        public readonly FailKind Kind; public readonly byte[] SentHeader;
        public SecsRequestException(FailKind k, string m, byte[] h = null) : base(m) { Kind = k; SentHeader = h; }
    }

    public sealed class HsmsConnection : ISecsLink
    {
        internal sealed class Link
        {
            public Socket Sock; public readonly object SendLock = new object();
            public volatile bool Selected, Closed; public DateTime ConnectedAt = DateTime.UtcNow, LastLinktest = DateTime.UtcNow;
            public volatile bool ProbeNow; public string Remote;
            public uint ControlSys; public DateTime ControlDue = DateTime.MaxValue; public readonly object CtlLock = new object();
        }
        sealed class Pending { public byte S, F; public byte[] Header; public Link Link; public Message Reply; public SecsRequestException Error; public readonly ManualResetEventSlim Done = new ManualResetEventSlim(); }

        readonly HsmsSettings cfg; readonly ConcurrentDictionary<uint, Pending> pending = new ConcurrentDictionary<uint, Pending>();
        readonly BlockingCollection<Message> inbox = new BlockingCollection<Message>(20000);
        readonly object linkLock = new object(); readonly ManualResetEvent stop = new ManualResetEvent(false);
        TcpListener listener; Link link; int sys = Environment.TickCount & 0xFFFFF; volatile bool stopping;

        public event Action<LinkState, string> StateChanged;
        public event Action<Message> Primary;             // 상대가 먼저 보낸 메시지. 한 스레드에서 순서대로 호출
        public event Action<string, Message> Traffic;     // "SEND"/"RECV"
        public event Action<string> Log;

        public HsmsConnection(HsmsSettings s) { cfg = s; }
        public LinkState State { get { var l = link; return l == null ? LinkState.NotConnected : l.Selected ? LinkState.Selected : LinkState.Connected; } }
        public int BoundPort { get { return listener == null ? cfg.Port : ((IPEndPoint)listener.LocalEndpoint).Port; } }

        public void Start()
        {
            if (!cfg.Active)
            {
                listener = new TcpListener(IPAddress.Parse(cfg.Ip), cfg.Port) { ExclusiveAddressUse = true };
                listener.Start(4);
                Run("HSMS accept", AcceptLoop);
            }
            else Run("HSMS connect", ConnectLoop);
            Run("HSMS monitor", MonitorLoop);
            Run("HSMS dispatch", DispatchLoop);
        }
        static void Run(string name, ThreadStart f) { new Thread(f) { IsBackground = true, Name = name }.Start(); }
        void Say(string s) { var h = Log; if (h != null) try { h(s); } catch { } }

        void AcceptLoop()
        {
            while (!stopping)
            {
                Socket s;
                try { s = listener.AcceptSocket(); }
                catch (Exception e) { if (stopping) return; Say("접속 대기 오류: " + e.Message); if (stop.WaitOne(1000)) return; continue; }
                Link cur = link;
                if (cur != null)
                {
                    // 이미 연결 중이면 새 접속은 거절하고, 기존 연결이 살아 있는지 바로 확인한다.
                    Say("추가 접속 거절(이미 연결됨): " + Name(s)); cur.ProbeNow = true;
                    try { s.Close(); } catch { }
                    continue;
                }
                var l = Open(s); Run("HSMS receive", () => ReceiveLoop(l));
            }
        }
        void ConnectLoop()
        {
            while (!stopping)
            {
                Socket s = null;
                try
                {
                    s = new Socket(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp);
                    var ar = s.BeginConnect(IPAddress.Parse(cfg.Ip), cfg.Port, null, null);
                    if (!ar.AsyncWaitHandle.WaitOne(cfg.T6)) throw new TimeoutException("접속 시간 초과");
                    s.EndConnect(ar);
                    var l = Open(s);
                    lock (l.CtlLock) { l.ControlSys = NextSys(); l.ControlDue = DateTime.UtcNow.AddMilliseconds(cfg.T6); }
                    SendControl(l, 1, 0, l.ControlSys, 0xFFFF);
                    ReceiveLoop(l);
                }
                catch (Exception e) { if (!stopping) Say("접속 실패: " + e.Message); if (s != null) try { s.Close(); } catch { } }
                if (stop.WaitOne(cfg.T5)) return;
            }
        }
        static string Name(Socket s) { try { return s.RemoteEndPoint.ToString(); } catch { return "?"; } }
        Link Open(Socket s)
        {
            s.NoDelay = true; s.SendTimeout = cfg.SendTimeoutMs;
            var l = new Link { Sock = s, Remote = Name(s) };
            lock (linkLock) link = l;
            Notify(LinkState.Connected, l.Remote); return l;
        }
        void Notify(LinkState st, string why) { Say("연결 상태: " + st + " (" + why + ")"); var h = StateChanged; if (h != null) try { h(st, why); } catch (Exception e) { Say("상태 알림 오류: " + e); } }

        void Close(Link l, string why)
        {
            lock (linkLock) { if (l.Closed) return; l.Closed = true; if (link == l) link = null; }
            try { l.Sock.Shutdown(SocketShutdown.Both); } catch { }
            try { l.Sock.Close(); } catch { }
            foreach (var kv in pending)
                if (kv.Value.Link == l) Fail(kv.Key, new SecsRequestException(FailKind.Disconnected, "연결 끊김: " + why, kv.Value.Header));
            Notify(LinkState.NotConnected, why);
        }
        void Fail(uint id, SecsRequestException e) { Pending p; if (pending.TryRemove(id, out p)) { p.Error = e; p.Done.Set(); } }

        void ReadExact(Link l, byte[] b, int off, int n, bool idle)
        {
            while (n > 0)
            {
                l.Sock.ReceiveTimeout = idle ? 0 : cfg.T8; // 메시지 중간에서만 T8 적용
                int r = l.Sock.Receive(b, off, n, SocketFlags.None);
                if (r == 0) throw new Exception("상대가 연결을 닫음");
                off += r; n -= r; idle = false;
            }
        }
        void ReceiveLoop(Link l)
        {
            var len = new byte[4]; string why = "종료";
            try
            {
                while (!l.Closed)
                {
                    ReadExact(l, len, 0, 4, true);
                    long n = ((long)len[0] << 24) | ((long)len[1] << 16) | ((long)len[2] << 8) | len[3];
                    if (n < 10) throw new Exception("잘못된 길이 " + n);
                    var head = new byte[10]; ReadExact(l, head, 0, 10, false);
                    if (n > cfg.MaxMessageBytes)
                    {
                        if (l.Selected && head[5] == 0) SendS9(l, 11, head);
                        throw new Exception("메시지가 너무 큼 " + n);
                    }
                    var body = new byte[n - 10]; ReadExact(l, body, 0, body.Length, false);
                    if (!OnFrame(l, head, body)) { why = "상대가 종료 요청"; break; }
                }
            }
            catch (SocketException e) { why = e.SocketErrorCode == SocketError.TimedOut ? "T8 시간 초과(메시지가 중간에 멈춤)" : e.SocketErrorCode.ToString(); }
            catch (Exception e) { why = e.Message; }
            Close(l, why);
        }

        bool OnFrame(Link l, byte[] h, byte[] body)
        {
            byte pt = h[4], st = h[5]; uint sb = Sys(h); ushort sid = (ushort)((h[0] << 8) | h[1]);
            if (pt != 0) { SendControl(l, 7, 2, sb, sid, pt); return true; }
            switch (st)
            {
                case 0: return OnData(l, h, body, sb, sid);
                case 1:
                    bool was = l.Selected; SendControl(l, 2, (byte)(was ? 1 : 0), sb, sid);
                    if (!was) { l.Selected = true; l.LastLinktest = DateTime.UtcNow; Notify(LinkState.Selected, l.Remote); }
                    return true;
                case 2:
                    lock (l.CtlLock) { if (sb != l.ControlSys) return true; l.ControlDue = DateTime.MaxValue; }
                    if (h[3] != 0 && h[3] != 1) throw new Exception("Select 거절 " + h[3]);
                    l.Selected = true; l.LastLinktest = DateTime.UtcNow; Notify(LinkState.Selected, l.Remote); return true;
                case 3: SendControl(l, 4, (byte)(l.Selected ? 0 : 1), sb, sid); return !l.Selected; // 단일 세션이므로 해제 = 종료
                case 5: SendControl(l, 6, 0, sb, sid); return true;
                case 6: lock (l.CtlLock) if (sb == l.ControlSys) l.ControlDue = DateTime.MaxValue; return true;
                case 7: Say("상대가 메시지를 거절함, 이유 " + h[3]); Fail(sb, new SecsRequestException(FailKind.Rejected, "HSMS Reject " + h[3])); return true;
                case 9: return false;
                case 4: return true;
                default: SendControl(l, 7, 1, sb, sid, st); return true;
            }
        }
        bool OnData(Link l, byte[] h, byte[] body, uint sb, ushort sid)
        {
            if (!l.Selected) { SendControl(l, 7, 4, sb, sid, 0); return true; }
            var m = new Message { Header = h, Stream = (byte)(h[2] & 0x7F), W = (h[2] & 0x80) != 0, Function = h[3], SystemBytes = sb, Link = l };
            bool primary = (m.Function & 1) == 1;
            if (cfg.CheckDeviceId && (sid & 0x7FFF) != cfg.DeviceId && m.Stream != 9) { Say("장비 번호가 다름: " + (sid & 0x7FFF)); if (primary) SendS9(l, 1, h); return true; }
            try { m.Body = Item.Decode(body); }
            catch (SecsFormatException e)
            {
                Say(m.Name + " 본문 해석 실패: " + e.Message);
                if (m.Stream != 9) SendS9(l, 7, h);
                if (!primary) Fail(sb, new SecsRequestException(FailKind.Rejected, "응답 본문 해석 실패"));
                return true;
            }
            Tell("RECV", m);
            if (m.Stream == 9 && m.Body != null && m.Body.Type == Fmt.B && m.Body.Raw.Length == 10)
                Fail(Sys(m.Body.Raw), new SecsRequestException(FailKind.Rejected, "상대가 " + m.Name + " 로 거부", m.Body.Raw));
            if (!primary)
            {
                Pending p;
                if (!pending.TryGetValue(sb, out p) || p.S != m.Stream && m.Function != 0) { Say("짝이 없는 응답 " + m.Name + " (늦게 도착했을 수 있음)"); return true; }
                if (m.Function == 0) Fail(sb, new SecsRequestException(FailKind.Aborted, "상대가 거래 취소(" + m.Name + ")", p.Header));
                else if (m.Function != p.F + 1) Say("예상과 다른 응답 " + m.Name);
                else if (pending.TryRemove(sb, out p)) { p.Reply = m; p.Done.Set(); }
                return true;
            }
            if (!inbox.TryAdd(m, 5000)) throw new Exception("처리하지 못한 메시지가 너무 많음");
            return true;
        }
        void DispatchLoop()
        {
            try
            {
                foreach (var m in inbox.GetConsumingEnumerable())
                {
                    if (m.Link.Closed) continue;
                    var h = Primary; if (h == null) continue;
                    try { h(m); } catch (Exception e) { Say(m.Name + " 처리 오류: " + e); }
                }
            }
            catch (ObjectDisposedException) { }
        }
        void MonitorLoop()
        {
            while (!stop.WaitOne(100))
            {
                var l = link; if (l == null) continue; var now = DateTime.UtcNow;
                try
                {
                    if (!l.Selected && (now - l.ConnectedAt).TotalMilliseconds > cfg.T7) { Close(l, "T7 시간 초과(Select 없음)"); continue; }
                    bool late, idle; lock (l.CtlLock) { late = now > l.ControlDue; idle = l.ControlDue == DateTime.MaxValue; }
                    if (late) { Close(l, "T6 시간 초과(응답 없음)"); continue; }
                    if (l.Selected && idle && (l.ProbeNow || cfg.LinktestMs > 0 && (now - l.LastLinktest).TotalMilliseconds > cfg.LinktestMs))
                    {
                        l.ProbeNow = false; l.LastLinktest = now; uint id = NextSys();
                        lock (l.CtlLock) { l.ControlSys = id; l.ControlDue = now.AddMilliseconds(cfg.T6); }
                        SendControl(l, 5, 0, id, 0xFFFF);
                    }
                }
                catch (Exception e) { Say("감시 오류: " + e.Message); }
            }
        }

        static uint Sys(byte[] h) { return ((uint)h[6] << 24) | ((uint)h[7] << 16) | ((uint)h[8] << 8) | h[9]; }
        uint NextSys() { return unchecked((uint)Interlocked.Increment(ref sys)); }
        static byte[] Head(ushort sid, byte b2, byte b3, byte st, uint sb)
        { return new[] { (byte)(sid >> 8), (byte)sid, b2, b3, (byte)0, st, (byte)(sb >> 24), (byte)(sb >> 16), (byte)(sb >> 8), (byte)sb }; }
        void SendControl(Link l, byte st, byte b3, uint sb, ushort sid, byte b2 = 0) { Write(l, Head(sid, b2, b3, st, sb), null); }
        void Write(Link l, byte[] h, byte[] body)
        {
            int n = 10 + (body == null ? 0 : body.Length); var f = new byte[4 + n];
            f[0] = (byte)(n >> 24); f[1] = (byte)(n >> 16); f[2] = (byte)(n >> 8); f[3] = (byte)n;
            Buffer.BlockCopy(h, 0, f, 4, 10); if (body != null) Buffer.BlockCopy(body, 0, f, 14, body.Length);
            try
            {
                lock (l.SendLock)
                {
                    int p = 0; while (p < f.Length) { int k = l.Sock.Send(f, p, f.Length - p, SocketFlags.None); if (k <= 0) throw new Exception("전송 실패"); p += k; }
                }
            }
            catch (Exception e) { Close(l, "전송 실패: " + e.Message); throw new SecsRequestException(FailKind.Disconnected, "전송 실패: " + e.Message, h); }
        }
        Message Post(Link l, byte s, byte f, bool w, uint sb, Item body)
        {
            var h = Head(cfg.DeviceId, (byte)(s | (w ? 0x80 : 0)), f, 0, sb);
            var m = new Message { Header = h, Stream = s, Function = f, W = w, SystemBytes = sb, Body = body, Link = l };
            var bytes = Item.Encode(body); Tell("SEND", m); Write(l, h, bytes); return m;
        }
        void Tell(string d, Message m) { var h = Traffic; if (h != null) try { h(d, m); } catch { } }
        void SendS9(Link l, byte f, byte[] header) { try { Post(l, 9, f, false, NextSys(), Item.B((byte[])header.Clone())); } catch (SecsRequestException) { } }

        /// <summary>메시지를 보내고 응답을 기다린다. 실패하면 SecsRequestException.</summary>
        public Message Request(byte s, byte f, Item body)
        {
            var l = link; if (l == null || !l.Selected) throw new SecsRequestException(FailKind.NotSelected, "연결되지 않음");
            uint sb = NextSys(); var p = new Pending { S = s, F = f, Link = l, Header = Head(cfg.DeviceId, (byte)(s | 0x80), f, 0, sb) };
            pending[sb] = p;
            try
            {
                Post(l, s, f, true, sb, body);
                if (l.Closed && !p.Done.IsSet) Fail(sb, new SecsRequestException(FailKind.Disconnected, "연결 끊김", p.Header));
                if (!p.Done.Wait(cfg.T3)) { Pending x; if (pending.TryRemove(sb, out x)) throw new SecsRequestException(FailKind.T3Timeout, "S" + s + "F" + f + " 응답 없음(T3)", p.Header); p.Done.Wait(1000); }
                if (p.Error != null) throw p.Error;
                return p.Reply;
            }
            finally { Pending x; pending.TryRemove(sb, out x); }
        }
        public void Send(byte s, byte f, Item body)
        {
            var l = link; if (l == null || !l.Selected) throw new SecsRequestException(FailKind.NotSelected, "연결되지 않음");
            Post(l, s, f, false, NextSys(), body);
        }
        /// <summary>받은 메시지에 응답. 그 사이 연결이 바뀌었으면 보내지 않는다.</summary>
        public void Reply(Message m, byte function, Item body)
        {
            if (!m.W || m.Link.Closed) return;
            try { Post(m.Link, m.Stream, function, false, m.SystemBytes, body); } catch (SecsRequestException) { }
        }
        public void SendError(byte function, byte[] header) { var l = link; if (l != null && l.Selected) SendS9(l, function, header); }
        public void SendErrorFor(Message m, byte function) { if (!m.Link.Closed) SendS9(m.Link, function, m.Header); }
        public void Dispose()
        {
            if (stopping) return; stopping = true; stop.Set();
            try { if (listener != null) listener.Stop(); } catch { }
            var l = link;
            if (l != null) { if (l.Selected) try { SendControl(l, 9, 0, NextSys(), 0xFFFF); } catch { } Close(l, "프로그램 종료"); }
            try { inbox.CompleteAdding(); } catch { }
        }
    }
}
