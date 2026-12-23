// 시험용 상대역: SECS-II 본문 변환. 본체(C++)와 따로 만든 것이라 서로 맞는지 비교할 수 있다. 외부 라이브러리 없음.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text;

namespace GemDriver
{
    /// <summary>항목 형식. 값은 SECS-II 형식 코드(6비트).</summary>
    public enum Fmt : byte
    {
        L = 0x00, B = 0x08, BL = 0x09, A = 0x10, J = 0x11, W = 0x12,
        I8 = 0x18, I1 = 0x19, I2 = 0x1A, I4 = 0x1C, F8 = 0x20, F4 = 0x24,
        U8 = 0x28, U1 = 0x29, U2 = 0x2A, U4 = 0x2C
    }

    public sealed class SecsFormatException : Exception { public SecsFormatException(string m) : base(m) { } }

    /// <summary>SECS-II 항목 하나. 리스트가 아니면 원본 바이트를 그대로 들고 있어 변환 손실이 없다.</summary>
    public sealed class Item
    {
        const int MaxDepth = 64, MaxLen = 0xFFFFFF;
        static readonly Encoding Latin1 = Encoding.GetEncoding(28591);
        static readonly Item[] None = new Item[0];
        public readonly Fmt Type;
        public readonly IList<Item> Items;   // Type == L
        public readonly byte[] Raw;          // Type != L (빅엔디언)

        Item(IList<Item> items) { Type = Fmt.L; Items = items; }
        Item(Fmt t, byte[] raw) { Type = t; Raw = raw; Items = None; }

        // ---- 만들기 ----
        public static Item L(params Item[] a) { return new Item(a); }
        public static Item L(IEnumerable<Item> a) { return new Item(a.ToArray()); }
        public static Item A(string s) { return new Item(Fmt.A, Latin1.GetBytes(s ?? "")); }
        public static Item B(params byte[] b) { return new Item(Fmt.B, b); }
        public static Item Bool(bool v) { return new Item(Fmt.BL, new[] { (byte)(v ? 1 : 0) }); }
        public static Item U1(byte v) { return new Item(Fmt.U1, new[] { v }); }
        public static Item U2(ushort v) { return Num(Fmt.U2, v); }
        public static Item U4(uint v) { return Num(Fmt.U4, v); }
        public static Item Num(Fmt t, object v) { return Make(t, v); }

        /// <summary>W 항목(여러 나라 글자): 문자 코드 2바이트 + 글자</summary>
        public static Item W(int code, string s) { return new Item(Fmt.W, s == "" ? new byte[0] : new[] { (byte)(code >> 8), (byte)code }.Concat(Enc(code).GetBytes(s)).ToArray()); }
        static Encoding Enc(int code) { switch (code) { case 1: return Encoding.BigEndianUnicode; case 2: return new UTF8Encoding(false); case 3: return Encoding.ASCII; case 4: return Latin1; case 5: case 6: return Encoding.GetEncoding(874); case 8: return Encoding.GetEncoding(932); case 9: return Encoding.GetEncoding(20932); case 10: return Encoding.GetEncoding(949); case 11: case 12: return Encoding.GetEncoding(936); case 13: return Encoding.GetEncoding(950); default: throw new SecsFormatException("모르는 문자 코드 " + code); } }

        static int Width(Fmt t)
        {
            switch (t)
            {
                case Fmt.I8: case Fmt.U8: case Fmt.F8: return 8;
                case Fmt.I4: case Fmt.U4: case Fmt.F4: return 4;
                case Fmt.I2: case Fmt.U2: return 2;
                default: return 1;
            }
        }

        /// <summary>형식과 값으로 만든다. 값은 숫자, 문자열, bool, 또는 그 배열. 범위를 넘으면 예외.</summary>
        public static Item Make(Fmt t, object v)
        {
            if (t == Fmt.L)
            {
                var e = v as IEnumerable;
                if (v == null) return L();
                if (e == null || v is string) throw new SecsFormatException("L 형식에는 배열이 필요합니다");
                return L(e.Cast<object>().Select(FromJson));
            }
            if (t == Fmt.A || t == Fmt.J)
            {
                string s = v == null ? "" : Convert.ToString(v, CultureInfo.InvariantCulture);
                foreach (char c in s) if (c > 255) throw new SecsFormatException("ASCII 항목에 넣을 수 없는 문자: " + c);
                return new Item(t, Latin1.GetBytes(s));
            }
            if (t == Fmt.W) return v is byte[] ? new Item(t, (byte[])v) : W(1, Convert.ToString(v));
            if (v is byte[] && (t == Fmt.B || t == Fmt.U1)) return new Item(t, (byte[])v);
            object[] vals = v == null ? new object[0] : (v is IEnumerable && !(v is string)) ? ((IEnumerable)v).Cast<object>().ToArray() : new[] { v };
            int w = Width(t);
            var raw = new byte[vals.Length * w];
            for (int i = 0; i < vals.Length; i++)
            {
                byte[] b;
                try
                {
                    var c = CultureInfo.InvariantCulture; object x = vals[i];
                    if (x is decimal && (t == Fmt.F4 || t == Fmt.F8)) x = ((decimal)x).ToString(c); // decimal→실수 직접 변환은 끝자리가 틀어진다
                    if (x is string && ((string)x).StartsWith("0x", StringComparison.OrdinalIgnoreCase)) x = Convert.ToUInt64(((string)x).Substring(2), 16);
                    switch (t)
                    {
                        case Fmt.B: case Fmt.U1: b = new[] { Convert.ToByte(x, c) }; break;
                        case Fmt.BL: b = new[] { (byte)(Convert.ToBoolean(x, c) ? 1 : 0) }; break;
                        case Fmt.I1: b = new[] { unchecked((byte)Convert.ToSByte(x, c)) }; break;
                        case Fmt.I2: b = BitConverter.GetBytes(Convert.ToInt16(x, c)); break;
                        case Fmt.I4: b = BitConverter.GetBytes(Convert.ToInt32(x, c)); break;
                        case Fmt.I8: b = BitConverter.GetBytes(Convert.ToInt64(x, c)); break;
                        case Fmt.U2: b = BitConverter.GetBytes(Convert.ToUInt16(x, c)); break;
                        case Fmt.U4: b = BitConverter.GetBytes(Convert.ToUInt32(x, c)); break;
                        case Fmt.U8: b = BitConverter.GetBytes(Convert.ToUInt64(x, c)); break;
                        case Fmt.F4: b = BitConverter.GetBytes(Convert.ToSingle(x, c)); break;
                        case Fmt.F8: b = BitConverter.GetBytes(Convert.ToDouble(x, c)); break;
                        default: throw new SecsFormatException("모르는 형식 " + t);
                    }
                }
                catch (SecsFormatException) { throw; }
                catch (Exception ex) { throw new SecsFormatException(t + " 값 오류 '" + vals[i] + "': " + ex.Message); }
                if (w > 1) Array.Reverse(b);
                Buffer.BlockCopy(b, 0, raw, i * w, w);
            }
            return new Item(t, raw);
        }

        // ---- 읽기 ----
        public int Count { get { return Type == Fmt.L ? Items.Count : Raw.Length / Width(Type); } }
        [System.Runtime.CompilerServices.IndexerName("At")]
        public Item this[int i]
        {
            get
            {
                if (Type != Fmt.L || i >= Items.Count) throw new SecsFormatException("리스트 항목 " + i + " 없음");
                return Items[i];
            }
        }
        public string Text
        {
            get
            {
                if (Type == Fmt.A || Type == Fmt.J) return Latin1.GetString(Raw); if (Type == Fmt.W) return Raw.Length < 2 ? "" : Enc(Raw[0] << 8 | Raw[1]).GetString(Raw, 2, Raw.Length - 2);
                if (Type == Fmt.L) throw new SecsFormatException("문자열이 아님");
                return Count == 0 ? "" : Convert.ToString(Value(0), CultureInfo.InvariantCulture);
            }
        }
        public object Value(int i)
        {
            int w = Width(Type);
            if (Type == Fmt.L || i < 0 || (i + 1) * w > Raw.Length) throw new SecsFormatException("값 " + i + " 없음");
            if (w == 1)
            {
                if (Type == Fmt.BL) return Raw[i] != 0;
                if (Type == Fmt.I1) return (int)unchecked((sbyte)Raw[i]);
                return (int)Raw[i];
            }
            var b = new byte[w];
            Buffer.BlockCopy(Raw, i * w, b, 0, w); Array.Reverse(b);
            switch (Type)
            {
                case Fmt.I2: return (int)BitConverter.ToInt16(b, 0);
                case Fmt.I4: return BitConverter.ToInt32(b, 0);
                case Fmt.I8: return BitConverter.ToInt64(b, 0);
                case Fmt.U2: return (int)BitConverter.ToUInt16(b, 0);
                case Fmt.U4: return (long)BitConverter.ToUInt32(b, 0);
                case Fmt.U8: return BitConverter.ToUInt64(b, 0);
                case Fmt.F4: return BitConverter.ToSingle(b, 0);
                default: return BitConverter.ToDouble(b, 0);
            }
        }
        /// <summary>ID 등 0 이상 정수. 어떤 정수 형식이나 숫자 문자열로 와도 받는다.</summary>
        public long Int(int i = 0)
        {
            if (Type == Fmt.A)
            {
                long r;
                if (i == 0 && long.TryParse(Text.Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture, out r)) return r;
                throw new SecsFormatException("숫자가 아님: " + Text);
            }
            if (Type == Fmt.F4 || Type == Fmt.F8) throw new SecsFormatException("정수가 아님");
            try { return Convert.ToInt64(Value(i), CultureInfo.InvariantCulture); }
            catch (OverflowException) { throw new SecsFormatException("값이 너무 큼"); }
        }
        public Item NeedList(int n = -1)
        {
            if (Type != Fmt.L || (n >= 0 && Items.Count != n)) throw new SecsFormatException("L[" + n + "] 필요");
            return this;
        }

        // ---- 바이트 변환 ----
        public static byte[] Encode(Item it)
        {
            if (it == null) return new byte[0];
            var buf = new byte[it.Size()]; int p = 0; it.Write(buf, ref p); return buf;
        }
        int Size()
        {
            int n = Type == Fmt.L ? Items.Count : Raw.Length;
            if (n > MaxLen) throw new SecsFormatException("항목이 너무 큼");
            int s = 1 + (n < 256 ? 1 : n < 65536 ? 2 : 3);
            if (Type != Fmt.L) return checked(s + n);
            foreach (var x in Items) s = checked(s + x.Size());
            return s;
        }
        void Write(byte[] b, ref int p)
        {
            int n = Type == Fmt.L ? Items.Count : Raw.Length, k = n < 256 ? 1 : n < 65536 ? 2 : 3;
            b[p++] = (byte)(((int)Type << 2) | k);
            for (int i = k - 1; i >= 0; i--) b[p++] = (byte)(n >> (8 * i));
            if (Type == Fmt.L) { foreach (var x in Items) x.Write(b, ref p); }
            else { Buffer.BlockCopy(Raw, 0, b, p, n); p += n; }
        }
        public static Item Decode(byte[] b, int start = 0)
        {
            if (b.Length == start) return null;
            int p = start; var it = Read(b, ref p, 0);
            if (p != b.Length) throw new SecsFormatException("본문 뒤에 남는 바이트");
            return it;
        }
        static Item Read(byte[] b, ref int p, int depth)
        {
            if (depth > MaxDepth) throw new SecsFormatException("리스트가 너무 깊음");
            if (p >= b.Length) throw new SecsFormatException("본문이 중간에 끊김");
            int h = b[p++], k = h & 3; var t = (Fmt)(h >> 2);
            if (k == 0 || !Enum.IsDefined(typeof(Fmt), t)) throw new SecsFormatException("모르는 형식 바이트 0x" + h.ToString("X2"));
            if (p + k > b.Length) throw new SecsFormatException("길이가 끊김");
            int n = 0; while (k-- > 0) n = (n << 8) | b[p++];
            if (t == Fmt.L)
            {
                if (n > (b.Length - p) / 2) throw new SecsFormatException("리스트 개수가 본문보다 큼"); // 항목은 최소 2바이트
                var a = new Item[n];
                for (int i = 0; i < n; i++) a[i] = Read(b, ref p, depth + 1);
                return new Item(a);
            }
            if (n > b.Length - p) throw new SecsFormatException("값이 중간에 끊김");
            if (n % Width(t) != 0) throw new SecsFormatException("값 길이가 형식과 맞지 않음");
            var r = new byte[n]; Buffer.BlockCopy(b, p, r, 0, n); p += n;
            return new Item(t, r);
        }

        // ---- JSON (장비 프로그램과 주고받는 형식) : {"t":"U4","v":[1]} , 문자열은 A로 본다 ----
        public object ToJson()
        {
            object v;
            if (Type == Fmt.L) v = Items.Select(x => x.ToJson()).ToArray();
            else if (Type == Fmt.A || Type == Fmt.J) v = Text;
            else if (Type == Fmt.W) return new Dictionary<string, object> { { "t", "W" }, { "hex", string.Concat(Raw.Select(x => x.ToString("x2"))) } };
            else v = Enumerable.Range(0, Count).Select(Value).ToArray();
            return new Dictionary<string, object> { { "t", Type.ToString() }, { "v", v } };
        }
        public static Item FromJson(object o)
        {
            if (o == null) return null;
            if (o is Item) return (Item)o;
            if (o is string) return A((string)o);
            var d = o as IDictionary<string, object>; object t, v; Fmt f;
            if (d == null || !d.TryGetValue("t", out t) || !Enum.TryParse(Convert.ToString(t), out f) || !Enum.IsDefined(typeof(Fmt), f))
                throw new SecsFormatException("항목은 {\"t\":형식,\"v\":값} 이어야 합니다");
            if (d.TryGetValue("hex", out v)) { string h = (string)v; return new Item(f, Enumerable.Range(0, h.Length / 2).Select(i => Convert.ToByte(h.Substring(i * 2, 2), 16)).ToArray()); }
            object c; d.TryGetValue("v", out v); return f == Fmt.W && d.TryGetValue("code", out c) ? W(Convert.ToInt32(c), (string)v) : Make(f, v);
        }

        // ---- 로그용 글자 표시 ----
        public string ToSml(int maxLines = int.MaxValue)
        {
            var sb = new StringBuilder(); int lines = 0; Sml(sb, 1, maxLines, ref lines);
            if (lines > maxLines) sb.Append("\t... (").Append(lines - maxLines).Append("줄 생략)\r\n");
            return sb.ToString();
        }
        void Sml(StringBuilder sb, int d, int max, ref int lines)
        {
            bool show = ++lines <= max;
            if (Type == Fmt.L)
            {
                if (show) sb.Append('\t', d).Append("<L[").Append(Items.Count).Append(Items.Count == 0 ? "]>\r\n" : "]\r\n");
                if (Items.Count == 0) return;
                foreach (var x in Items) x.Sml(sb, d + 1, max, ref lines);
                if (++lines <= max) sb.Append('\t', d).Append(">\r\n");
                return;
            }
            if (!show) return;
            sb.Append('\t', d).Append('<').Append(Type).Append('[').Append(Count).Append(']');
            if (Type == Fmt.A || Type == Fmt.J) sb.Append(" \"").Append(new string(Text.Select(c => c < 32 ? '.' : c).ToArray())).Append('"');
            else
            {
                for (int i = 0; i < Count && i < 16; i++) sb.Append(' ').Append(Type == Fmt.B ? "0x" + Raw[i].ToString("x2") : Convert.ToString(Value(i), CultureInfo.InvariantCulture));
                if (Count > 16) sb.Append(" ...");
            }
            sb.Append(">\r\n");
        }
        public override string ToString() { return ToSml(20).Trim(); }
    }
}
