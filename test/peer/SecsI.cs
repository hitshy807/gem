// 시험용 상대역: SECS-I (직렬 통신, RS-232). 한 번에 한쪽만 보낸다: ENQ → EOT → 블록(본문 최대 244바이트) → ACK
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Net.Sockets;
using System.Threading;

namespace GemDriver
{
    /// <summary>통신 방식(HSMS, SECS-I)에 상관없이 GEM 동작이 쓰는 기능.</summary>
    public interface ISecsLink : IDisposable
    {
        event Action<LinkState, string> StateChanged; event Action<Message> Primary; event Action<string, Message> Traffic; event Action<string> Log;
        LinkState State { get; }
        int BoundPort { get; }
        void Start();
        Message Request(byte s, byte f, Item body);
        void Send(byte s, byte f, Item body);
        void Reply(Message m, byte function, Item body);
        void SendError(byte function, byte[] header);
        void SendErrorFor(Message m, byte function);
    }

    public sealed class SecsISettings
    {
        public string Port = "COM1";               // "COM1", 또는 직렬-이더넷 변환기용 "tcp:주소:포트"
        public int Baud = 9600; public ushort DeviceId = 0; public bool CheckDeviceId = true;
        public bool Equipment = true;              // 장비 쪽이 우선권을 가진다. 동시에 보내려 하면 서버가 양보한다
        public int T1 = 500, T2 = 10000, T3 = 45000, T4 = 45000, Retry = 3, ReopenMs = 5000, MaxMessageBytes = 7990000;
    }

    public sealed class SecsIConnection : ISecsLink
    {
        const int ENQ = 5, EOT = 4, ACK = 6, NAK = 21, BlockData = 244;
        sealed class Job { public List<byte[]> Blocks; public int Next; public volatile bool Failed; public readonly ManualResetEventSlim Sent = new ManualResetEventSlim(); }
        sealed class Pending { public byte S, F; public byte[] Header; public Message Reply; public SecsRequestException Error; public readonly ManualResetEventSlim Done = new ManualResetEventSlim(); }
        sealed class Part { public MemoryStream Data = new MemoryStream(); public int Block; public DateTime At; }

        readonly SecsISettings cfg; readonly object io = new object(); readonly Queue<byte> rx = new Queue<byte>(); readonly Queue<Job> tx = new Queue<Job>();
        readonly ConcurrentDictionary<uint, Pending> pending = new ConcurrentDictionary<uint, Pending>(); readonly BlockingCollection<Message> inbox = new BlockingCollection<Message>(20000);
        readonly Dictionary<string, Part> parts = new Dictionary<string, Part>(); readonly ManualResetEvent stop = new ManualResetEvent(false);
        Stream stream; Action close; byte[] last; DateTime lastAt; int sys = Environment.TickCount & 0xFFFFF; bool broken, faulted; volatile bool stopping; volatile LinkState state;

        public event Action<LinkState, string> StateChanged; public event Action<Message> Primary; public event Action<string, Message> Traffic; public event Action<string> Log;
        public SecsIConnection(SecsISettings s) { cfg = s; }
        public LinkState State { get { return state; } }
        public int BoundPort { get { return 0; } }
        public void Start() { Run("SECS-I port", PortLoop); Run("SECS-I dispatch", DispatchLoop); }
        static Thread Run(string n, ThreadStart f) { var t = new Thread(f) { IsBackground = true, Name = n }; t.Start(); return t; }
        void Say(string s) { var h = Log; if (h != null) try { h(s); } catch { } }
        void Notify(LinkState st, string why) { state = st; Say("연결 상태: " + st + " (" + why + ")"); var h = StateChanged; if (h != null) try { h(st, why); } catch (Exception e) { Say("상태 알림 오류: " + e); } }

        // ---------------- 포트 ----------------
        Stream Open(out Action shut)
        {
            if (cfg.Port.StartsWith("tcp:", StringComparison.OrdinalIgnoreCase))
            {
                var a = cfg.Port.Split(':'); if (a.Length != 3) throw new ArgumentException("tcp:주소:포트 형식이어야 합니다");
                var c = new TcpClient { NoDelay = true }; shut = c.Close;
                try { var ar = c.BeginConnect(a[1], int.Parse(a[2]), null, null); if (!ar.AsyncWaitHandle.WaitOne(5000)) throw new TimeoutException("접속 시간 초과"); c.EndConnect(ar); return c.GetStream(); } catch { c.Close(); throw; }
            }
            var p = new SerialPort(cfg.Port, cfg.Baud, Parity.None, 8, StopBits.One) { DtrEnable = true, RtsEnable = true, WriteTimeout = 5000 }; shut = p.Dispose;
            try { p.Open(); return p.BaseStream; } catch { p.Dispose(); throw; }
        }
        void PortLoop()
        {
            string said = null;
            while (!stopping)
            {
                Stream s; Action shut;
                try { s = Open(out shut); said = null; }
                catch (Exception e) { if (e.Message != said) Say("포트를 열 수 없음(" + cfg.Port + "): " + e.Message); said = e.Message; if (stop.WaitOne(cfg.ReopenMs)) return; continue; }
                lock (io) { rx.Clear(); broken = false; stream = s; close = shut; } last = null; parts.Clear(); faulted = false;
                var line = Run("SECS-I line", LineLoop); Notify(LinkState.Selected, cfg.Port); string why = "포트 닫힘";
                try { var b = new byte[512]; int n; while ((n = s.Read(b, 0, b.Length)) > 0) lock (io) { for (int i = 0; i < n; i++) rx.Enqueue(b[i]); Monitor.PulseAll(io); } } catch (Exception e) { why = e.Message; }
                Break(); line.Join(); Fail(why); Notify(LinkState.NotConnected, why); if (stop.WaitOne(1000)) return;
            }
        }
        void Break() { Action c; lock (io) { broken = true; c = close; close = null; Monitor.PulseAll(io); } if (c != null) try { c(); } catch { } }
        void Fail(string why)
        {
            lock (io) { while (tx.Count > 0) { var j = tx.Dequeue(); j.Failed = true; j.Sent.Set(); } }
            foreach (var kv in pending) Fail(kv.Key, new SecsRequestException(FailKind.Disconnected, "연결 끊김: " + why, kv.Value.Header));
        }
        void Fail(uint id, SecsRequestException e) { Pending p; if (pending.TryRemove(id, out p)) { p.Error = e; p.Done.Set(); } }

        // ---------------- 한 줄을 번갈아 쓰기 ----------------
        int Rx(int ms) // 한 글자 받기. 시간이 지나면 -1
        {
            var w = Stopwatch.StartNew();
            lock (io) { while (rx.Count == 0) { int left = ms - (int)w.ElapsedMilliseconds; if (broken) throw new IOException("포트 닫힘"); if (left <= 0) return -1; Monitor.Wait(io, left); } return rx.Dequeue(); }
        }
        void Put(params byte[] b) { stream.Write(b, 0, b.Length); }
        void LineLoop()
        {
            try
            {
                while (true)
                {
                    int b = -1; Job j = null;
                    lock (io) { if (!broken && rx.Count == 0 && tx.Count == 0) Monitor.Wait(io, 200); if (broken) return; if (rx.Count > 0) b = rx.Dequeue(); else if (tx.Count > 0) j = tx.Peek(); }
                    foreach (var k in parts.Where(p => (DateTime.UtcNow - p.Value.At).TotalMilliseconds > cfg.T4).Select(p => p.Key).ToList()) { parts.Remove(k); Say("T4 시간 초과: 다음 블록이 오지 않아 메시지를 버림"); }
                    if (b == ENQ) Receive(); else if (j != null) SendNext(j); // ENQ가 아닌 글자는 잡음으로 보고 버린다
                }
            }
            catch (Exception e) { if (!stopping) Say("직렬 통신 오류: " + e.Message); Break(); }
        }
        void SendNext(Job j)
        {
            bool ok = SendBlock(j.Blocks[j.Next]); if (ok && ++j.Next < j.Blocks.Count) return; // 블록 사이에는 상대가 끼어들 수 있다
            lock (io) tx.Dequeue(); j.Failed = !ok; if (ok) faulted = false; j.Sent.Set();
            if (ok || faulted) return;
            faulted = true; string why = "상대가 응답하지 않음(재시도 " + cfg.Retry + "회)"; foreach (var kv in pending) Fail(kv.Key, new SecsRequestException(FailKind.Disconnected, why, kv.Value.Header));
            Notify(LinkState.NotConnected, why); Notify(LinkState.Selected, cfg.Port); // 포트는 열려 있으므로 통신 확립(S1F13)부터 다시 한다
        }
        bool SendBlock(byte[] frame)
        {
            for (int n = 0; n <= cfg.Retry; n++)
            {
                bool go = false;
                while (true)
                {
                    Put(ENQ); bool yielded = false; var w = Stopwatch.StartNew();
                    while (!go && !yielded)
                    {
                        int b = Rx(Math.Max(0, cfg.T2 - (int)w.ElapsedMilliseconds)); if (b < 0) break;
                        if (b == EOT) go = true; else if (b == ENQ && !cfg.Equipment) { Receive(); yielded = true; }
                    }
                    if (!yielded) break;
                }
                if (!go) continue;
                Put(frame); if (Rx(cfg.T2) == ACK) return true;
            }
            return false;
        }
        void Receive()
        {
            Put(EOT); int len = Rx(cfg.T2); if (len < 0) { Put(NAK); return; }
            if (len < 10 || len > 254) { Quiet(); Put(NAK); Say("잘못된 블록 길이 " + len); return; }
            var b = new byte[len + 2]; for (int i = 0; i < b.Length; i++) { int x = Rx(cfg.T1); if (x < 0) { Put(NAK); Say("T1 시간 초과: 블록이 중간에 끊김"); return; } b[i] = (byte)x; }
            int sum = 0; for (int i = 0; i < len; i++) sum += b[i];
            if ((sum & 0xFFFF) != ((b[len] << 8) | b[len + 1])) { Quiet(); Put(NAK); Say("블록 검사값이 맞지 않아 다시 요청함"); return; }
            Put(ACK); faulted = false; OnBlock(b.Take(10).ToArray(), b, len);
        }
        void Quiet() { while (Rx(cfg.T1) >= 0) { } } // 상대가 다 보낼 때까지 기다린다

        // ---------------- 블록 → 메시지 ----------------
        void OnBlock(byte[] h, byte[] b, int len)
        {
            var now = DateTime.UtcNow; if (last != null && (now - lastAt).TotalMilliseconds < (cfg.Retry + 2.0) * cfg.T2 && last.SequenceEqual(h)) { lastAt = now; Say("같은 블록이 다시 와서 무시함"); return; }
            last = h; lastAt = now;
            if (((h[0] & 0x80) == 0) != cfg.Equipment) { Say("방향이 반대인 블록 무시"); return; }
            int no = ((h[4] & 0x7F) << 8) | h[5]; string key = BitConverter.ToString(h, 0, 4) + BitConverter.ToString(h, 6, 4); Part p; parts.TryGetValue(key, out p);
            if (no == 0 || no == 1 && (p == null || p.Block != 0)) parts[key] = p = new Part();
            else if (p == null || p.Block + 1 != no) { parts.Remove(key); Say("순서가 맞지 않는 블록 " + no + " 버림"); return; }
            p.Block = no; p.At = now; p.Data.Write(b, 10, len - 10); bool end = (h[4] & 0x80) != 0;
            if (p.Data.Length > cfg.MaxMessageBytes) { parts.Remove(key); S9(11, h); return; }
            if (end) { parts.Remove(key); OnMessage(h, p.Data.ToArray()); }
        }
        void OnMessage(byte[] h, byte[] body)
        {
            var m = new Message { Header = h, Stream = (byte)(h[2] & 0x7F), W = (h[2] & 0x80) != 0, Function = h[3], SystemBytes = ((uint)h[6] << 24) | ((uint)h[7] << 16) | ((uint)h[8] << 8) | h[9] }; bool primary = (m.Function & 1) == 1;
            int dev = ((h[0] & 0x7F) << 8) | h[1]; if (cfg.CheckDeviceId && dev != cfg.DeviceId && m.Stream != 9) { Say("장비 번호가 다름: " + dev); if (primary) S9(1, h); return; }
            try { m.Body = Item.Decode(body); }
            catch (SecsFormatException e) { Say(m.Name + " 본문 해석 실패: " + e.Message); if (m.Stream != 9) S9(7, h); if (!primary) Fail(m.SystemBytes, new SecsRequestException(FailKind.Rejected, "응답 본문 해석 실패")); return; }
            Tell("RECV", m);
            if (m.Stream == 9 && m.Body != null && m.Body.Type == Fmt.B && m.Body.Raw.Length == 10) { var r = m.Body.Raw; Fail(((uint)r[6] << 24) | ((uint)r[7] << 16) | ((uint)r[8] << 8) | r[9], new SecsRequestException(FailKind.Rejected, "상대가 " + m.Name + " 로 거부", r)); }
            if (primary) { if (!inbox.TryAdd(m)) Say(m.Name + " 버림: 처리하지 못한 메시지가 너무 많음"); return; }
            Pending p; if (!pending.TryGetValue(m.SystemBytes, out p) || p.S != m.Stream && m.Function != 0) { Say("짝이 없는 응답 " + m.Name + " (늦게 도착했을 수 있음)"); return; }
            if (m.Function == 0) Fail(m.SystemBytes, new SecsRequestException(FailKind.Aborted, "상대가 거래 취소(" + m.Name + ")", p.Header));
            else if (m.Function != p.F + 1) Say("예상과 다른 응답 " + m.Name); else if (pending.TryRemove(m.SystemBytes, out p)) { p.Reply = m; p.Done.Set(); }
        }
        void DispatchLoop()
        {
            foreach (var m in inbox.GetConsumingEnumerable()) { var h = Primary; if (h != null) try { h(m); } catch (Exception e) { Say(m.Name + " 처리 오류: " + e); } }
        }

        // ---------------- 보내기 ----------------
        uint NextSys() { return unchecked((uint)Interlocked.Increment(ref sys)); }
        byte[] Head(byte s, byte f, bool w, uint sb) { return new[] { (byte)((cfg.Equipment ? 0x80 : 0) | (cfg.DeviceId >> 8 & 0x7F)), (byte)cfg.DeviceId, (byte)(s | (w ? 0x80 : 0)), f, (byte)0x80, (byte)1, (byte)(sb >> 24), (byte)(sb >> 16), (byte)(sb >> 8), (byte)sb }; }
        Job Post(byte s, byte f, bool w, uint sb, Item body)
        {
            var data = Item.Encode(body); var h = Head(s, f, w, sb); int n = Math.Max(1, (data.Length + BlockData - 1) / BlockData); if (n > 32767) throw new SecsFormatException("SECS-I로 보내기에는 메시지가 너무 큼"); var j = new Job { Blocks = new List<byte[]>() };
            for (int i = 0; i < n; i++)
            {
                int k = Math.Min(BlockData, data.Length - i * BlockData); var b = new byte[1 + 10 + k + 2]; b[0] = (byte)(10 + k); Buffer.BlockCopy(h, 0, b, 1, 10); b[5] = (byte)((i == n - 1 ? 0x80 : 0) | (i + 1) >> 8); b[6] = (byte)(i + 1); Buffer.BlockCopy(data, i * BlockData, b, 11, k);
                int sum = 0; for (int x = 1; x < 11 + k; x++) sum += b[x]; b[11 + k] = (byte)(sum >> 8); b[12 + k] = (byte)sum; j.Blocks.Add(b);
            }
            Tell("SEND", new Message { Header = h, Stream = s, Function = f, W = w, SystemBytes = sb, Body = body });
            lock (io) { if (broken || stream == null) throw new SecsRequestException(FailKind.Disconnected, "연결되지 않음", h); tx.Enqueue(j); Monitor.PulseAll(io); }
            return j;
        }
        void Tell(string d, Message m) { var h = Traffic; if (h != null) try { h(d, m); } catch { } }
        void S9(byte f, byte[] header) { try { Post(9, f, false, NextSys(), Item.B((byte[])header.Clone())); } catch (SecsRequestException) { } }
        public Message Request(byte s, byte f, Item body)
        {
            if (state != LinkState.Selected) throw new SecsRequestException(FailKind.NotSelected, "연결되지 않음");
            uint sb = NextSys(); var p = new Pending { S = s, F = f, Header = Head(s, f, true, sb) }; pending[sb] = p;
            try
            {
                var j = Post(s, f, true, sb, body); j.Sent.Wait(); if (j.Failed) throw p.Error ?? new SecsRequestException(FailKind.Disconnected, "전송 실패: 상대가 응답하지 않음", p.Header);
                if (!p.Done.Wait(cfg.T3)) { Pending x; if (pending.TryRemove(sb, out x)) throw new SecsRequestException(FailKind.T3Timeout, "S" + s + "F" + f + " 응답 없음(T3)", p.Header); p.Done.Wait(1000); }
                if (p.Error != null) throw p.Error; return p.Reply;
            }
            finally { Pending x; pending.TryRemove(sb, out x); }
        }
        public void Send(byte s, byte f, Item body)
        {
            if (state != LinkState.Selected) throw new SecsRequestException(FailKind.NotSelected, "연결되지 않음");
            var j = Post(s, f, false, NextSys(), body); j.Sent.Wait(); if (j.Failed) throw new SecsRequestException(FailKind.Disconnected, "전송 실패: 상대가 응답하지 않음");
        }
        public void Reply(Message m, byte function, Item body) { if (m.W) try { Post(m.Stream, function, false, m.SystemBytes, body); } catch (SecsRequestException) { } }
        public void SendError(byte function, byte[] header) { S9(function, header); }
        public void SendErrorFor(Message m, byte function) { S9(function, m.Header); }
        public void Dispose() { if (stopping) return; stopping = true; stop.Set(); Break(); try { inbox.CompleteAdding(); } catch { } }
    }
}
