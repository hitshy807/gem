// GEM 나머지 기능: 한계값 감시(S2F45/47), 되돌려 보내기(S2F25), 긴 메시지 사전 문의(S2F39 등), 항목형 레시피(S7F23/25/27), 장비 쪽 상수 변경
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;

namespace GemDriver
{
    public sealed partial class GemEquipment
    {
        // ---------------- 한계값 감시 ----------------
        // 값이 위 한계 이상이면 "위", 아래 한계 이하면 "아래", 그 사이에서는 직전 상태를 유지한다. 위나 아래로 바뀔 때만 보고한다(처음부터 사이에 있다가 넘는 것도 보고).
        readonly Dictionary<string, bool?> zones = new Dictionary<string, bool?>();
        const int MaxLimits = 7;
        Item SetLimits(Item b)
        {
            var req = b.NeedList(2)[1].NeedList(); var bad = new List<Item>(); var next = new Dictionary<string, Dictionary<string, double[]>>(); var seen = new HashSet<long>();
            lock (sync)
            {
                foreach (var x in req.Items)
                {
                    x.NeedList(2); long vid = x[0].Int(); VarDef v; int lv = !vars.TryGetValue(vid, out v) ? 1 : v.limitEvent == 0 ? 2 : !seen.Add(vid) ? 3 : 0; var set = x[1].NeedList();
                    if (lv != 0) { bad.Add(Item.L(Id(vid), Item.B((byte)lv), Item.L())); continue; }
                    Dictionary<string, double[]> cur; var lim = saved.limits.TryGetValue(vid.ToString(), out cur) ? new Dictionary<string, double[]>(cur) : new Dictionary<string, double[]>(); if (set.Count == 0) lim.Clear();
                    var ids = new HashSet<long>();
                    foreach (var y in set.Items)
                    {
                        y.NeedList(2); long lid = y[0].Int(); var r = y[1].NeedList(); double up = 0, lo = 0; int why = lid < 1 || lid > MaxLimits ? 1 : !ids.Add(lid) ? 7 : 0;
                        if (why == 0 && r.Count > 0) { r.NeedList(2); why = LimitValue(r[0], out up); if (why == 0) why = LimitValue(r[1], out lo); if (why == 0) why = v.limitMax != null && up > Convert.ToDouble(v.limitMax) ? 2 : v.limitMin != null && lo < Convert.ToDouble(v.limitMin) ? 3 : up < lo ? 4 : 0; }
                        if (why != 0) { bad.Add(Item.L(Id(vid), Item.B(4), Item.L(y[0], Item.B((byte)why)))); break; }
                        if (r.Count == 0) lim.Remove(lid.ToString()); else lim[lid.ToString()] = new[] { up, lo };
                    }
                    next[vid.ToString()] = lim;
                }
                if (bad.Count > 0) return Item.L(Item.B(1), Item.L(bad)); // 하나라도 틀리면 전체를 적용하지 않는다
                if (req.Count == 0) saved.limits.Clear(); foreach (var kv in next) if (kv.Value.Count == 0) saved.limits.Remove(kv.Key); else saved.limits[kv.Key] = kv.Value;
                Save(); zones.Clear(); StartZones(); return Item.L(Item.B(0), Item.L());
            }
        }
        static int LimitValue(Item i, out double d)
        {
            d = 0; if (i.Type == Fmt.A) return double.TryParse(i.Text.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out d) ? 0 : 6;
            if (i.Type == Fmt.L || i.Type == Fmt.BL || i.Type == Fmt.B || i.Type == Fmt.J || i.Type == Fmt.W || i.Count != 1) return 5; d = Convert.ToDouble(i.Value(0), CultureInfo.InvariantCulture); return 0;
        }
        void StartZones() { foreach (var k in saved.limits.Keys) { long id = long.Parse(k); CheckLimits(id, GetValue(id)); } } // 정한 순간의 위치는 보고하지 않고 기억만 한다
        void CheckLimits(long id, Item now)
        {
            Dictionary<string, double[]> lim; if (saved.limits.Count == 0 || !saved.limits.TryGetValue(id.ToString(), out lim)) return; double x; if (LimitValue(now, out x) != 0) return;
            foreach (var l in lim.OrderBy(q => q.Key).ToList())
            {
                string k = id + ":" + l.Key; bool? was; bool known = zones.TryGetValue(k, out was); bool? z = x >= l.Value[0] ? true : x <= l.Value[1] ? false : was; zones[k] = z; if (!known || z == was) continue;
                var d = new Dictionary<long, object>(); foreach (var v in cfg.variables) if (v.builtin == "limitVariable") d[v.id] = id; else if (v.builtin == "eventLimit") d[v.id] = int.Parse(l.Key); else if (v.builtin == "transitionType") d[v.id] = z == true ? 0 : 1; // 0 = 아래에서 위로
                SendEvent(vars[id].limitEvent, d);
            }
        }
        Item LimitList(Item b)
        {
            var ids = b == null || b.Count == 0 ? vars.Values.Where(v => v.limitEvent != 0).Select(v => v.id).OrderBy(x => x).ToList() : b.NeedList().Items.Select(x => x.Int()).ToList();
            lock (sync) return Item.L(ids.Select(i =>
            {
                VarDef v; if (!vars.TryGetValue(i, out v) || v.limitEvent == 0) return Item.L(Id(i), Item.L()); var f = F(v.type); Func<object, Item> mk = o => o == null ? Item.A("") : Item.Make(f, o); Dictionary<string, double[]> lim; saved.limits.TryGetValue(i.ToString(), out lim);
                Func<double, Item> num = d => f == Fmt.F4 || f == Fmt.F8 || d == Math.Floor(d) ? Item.Make(f, d) : Item.Make(Fmt.F8, d);
                return Item.L(Id(i), Item.L(Item.A(v.unit), mk(v.limitMin), mk(v.limitMax), Item.L((lim ?? new Dictionary<string, double[]>()).OrderBy(q => q.Key).Select(q => Item.L(Item.B(byte.Parse(q.Key)), num(q.Value[0]), num(q.Value[1]))))));
            }));
        }

        // ---------------- 긴 메시지 사전 문의 ----------------
        // SECS-I에서 두 블록 이상인 보고는 S6F5로 먼저 물어보고 보낸다. HSMS에서는 묻지 않는다.
        bool Granted(byte s, byte f, Item body)
        {
            if (cfg.transport != "secs1" || !cfg.multiBlockInquire || s != 6 || f != 1 && f != 11) return true; int n = Item.Encode(body).Length; if (n <= 244) return true;
            for (int i = 0; i < 3; i++) { long g = hs.Request(6, 5, Item.L(f == 11 ? body[0] : Item.U4(unchecked((uint)++dataId)), Item.U4((uint)n))).Body.Int(); if (g == 0) return true; if (g != 1) break; stop.WaitOne(1000); }
            log.Write("서버가 긴 메시지를 받지 않겠다고 함(S6F6)"); return false;
        }

        // ---------------- 항목형 레시피 ----------------
        // 명령 코드와 인자의 목록으로 된 레시피. SECS 바이트 그대로 .fpp 파일에 둔다.
        string FormattedPath(string n) { return RecipeNameOk(n) ? Path.Combine(cfg.recipeDir, n + ".fpp") : null; }
        public bool RecipeExists(string n) { return RecipeNameOk(n) && (File.Exists(RecipePath(n)) || File.Exists(FormattedPath(n))); }
        static void CheckFormatted(Item b) { b.NeedList(4); if (b[0].Type == Fmt.L || b[1].Type == Fmt.L || b[2].Type == Fmt.L) throw new SecsFormatException("PPID, MDLN, SOFTREV 자리에 목록이 있음"); foreach (var c in b[3].NeedList().Items) { c.NeedList(2)[1].NeedList(); if (c[0].Type == Fmt.L) throw new SecsFormatException("명령 코드 자리에 목록이 있음"); } }
        static void WriteFile(string f, byte[] b) { string t = f + ".tmp"; File.WriteAllBytes(t, b); if (File.Exists(f)) File.Replace(t, f, null); else File.Move(t, f); }
        byte SaveFormatted(Item b)
        {
            CheckFormatted(b); string f = FormattedPath(b[0].Text); if (f == null) return 4; var raw = Item.Encode(b); if (raw.Length > cfg.recipeMaxBytes) return 2; WriteFile(f, raw); return 0;
        }
        static object FormattedJson(Item b) { return b[3].Items.Select(c => new Dictionary<string, object> { { "code", c[0].Text }, { "params", c[1].Items.Select(p => p.Type == Fmt.L ? p.ToJson() : p.Count == 1 || p.Type == Fmt.A ? p.Type == Fmt.A ? p.Text : p.Value(0) : (object)Enumerable.Range(0, p.Count).Select(p.Value).ToArray()).ToArray() } }).ToArray(); }
        /// <summary>받은 항목형 레시피를 검사하고 결과를 S7F27로 보낸다. 내용 검사는 장비 프로그램이 한다.</summary>
        void VerifyFormatted(Item b)
        {
            string pp = b[0].Text, rev = b[2].Text; var bad = new List<Item>();
            if (b[1].Text != cfg.model) bad.Add(Item.L(Item.U1(1), Item.U4(0), Item.A("MDLN IS INCONSISTENT"))); if (rev != "" && rev != cfg.softwareRevision) bad.Add(Item.L(Item.U1(2), Item.U4(0), Item.A("SOFTREV IS INCONSISTENT")));
            Action<IEnumerable<Item>> send = e => Later(() => { try { Request(7, 27, Item.L(Item.A(pp), Item.L(e))); } catch (SecsRequestException x) { log.Write("S7F27 전송 실패: " + x.Message); } });
            if (bad.Count > 0) { send(bad); return; }
            AskProgram(new HostRequest { Kind = "ask", Command = "recipeVerify", Data = new Dictionary<string, object> { { "ppid", pp }, { "path", FormattedPath(pp) }, { "commands", FormattedJson(b) } } }, (code, q) =>
            {
                if (code == 0) { send(new Item[0]); return; }
                var list = q.Errors ?? new List<object>(); if (list.Count == 0) { send(new[] { Item.L(Item.U1(5), Item.U4(0), Item.A(q.Text == "" ? "NOT VERIFIED BY EQUIPMENT PROGRAM" : Ascii(q.Text))) }); return; }
                send(list.OfType<IDictionary<string, object>>().Select(e => Item.L(Item.U1((byte)Num(e, "code", 5)), Item.U4((uint)Num(e, "seq", 0)), Item.A(Ascii(e.ContainsKey("text") ? Convert.ToString(e["text"]) : "")))).ToArray());
            });
        }
        static long Num(IDictionary<string, object> d, string k, long def) { object v; return d.TryGetValue(k, out v) && v != null ? Convert.ToInt64(v, CultureInfo.InvariantCulture) : def; }
        internal static string Ascii(string s) { var t = new string((s ?? "").Select(c => c < 32 || c > 126 ? '?' : c).ToArray()); return t.Length > 80 ? t.Substring(0, 80) : t; }
        static void Later(Action f) { System.Threading.Tasks.Task.Factory.StartNew(f, System.Threading.Tasks.TaskCreationOptions.LongRunning); }
        Item LoadFormatted(string pp) { string f = FormattedPath(pp); return f != null && File.Exists(f) ? Item.Decode(File.ReadAllBytes(f)) : Item.L(); }

        /// <summary>장비에서 만들거나 고친 항목형 레시피를 저장한다. commands: [{code, params:[..]}]. 숫자 형식을 정하려면 {"t":"U2","v":[1]} 로 준다.</summary>
        public void SaveFormattedLocal(string pp, IEnumerable<object> commands)
        {
            if (!RecipeNameOk(pp)) throw new ArgumentException("쓸 수 없는 레시피 이름: " + pp); bool had = File.Exists(FormattedPath(pp));
            var c = commands.Cast<IDictionary<string, object>>().Select(x => Item.L(Any(x["code"]), Item.L(((x.ContainsKey("params") ? x["params"] : null) as IEnumerable<object> ?? new object[0]).Select(Any)))).ToArray();
            WriteFile(FormattedPath(pp), Item.Encode(Item.L(Item.A(pp), Item.A(cfg.model), Item.A(cfg.softwareRevision), Item.L(c)))); RecipeChanged(pp, had ? 2 : 1);
        }
        static Item Any(object o)
        {
            if (o is bool) return Item.Bool((bool)o); if (o is int || o is long) { long v = Convert.ToInt64(o); return v >= 0 && v <= uint.MaxValue ? Item.U4((uint)v) : Item.Make(v >= int.MinValue && v < 0 ? Fmt.I4 : Fmt.I8, v); }
            if (o is decimal || o is double) return Item.Make(Fmt.F8, o); return Item.FromJson(o) ?? Item.A("");
        }
        /// <summary>장비에서 레시피를 만들거나(1) 고치거나(2) 지웠을 때(3) 서버에 알린다. builtin이 recipeChanged인 이벤트가 있어야 나간다.</summary>
        public void RecipeChanged(string pp, int status)
        {
            var d = new Dictionary<long, object>(); foreach (var v in cfg.variables) if (v.builtin == "recipeName") d[v.id] = pp; else if (v.builtin == "recipeChange") d[v.id] = status; foreach (var e in cfg.events.Where(e => e.builtin == "recipeChanged")) SendEvent(e.id, d);
        }
        public int UploadFormatted(string pp)
        {
            var b = LoadFormatted(pp); if (b.Count == 0) throw new ArgumentException("항목형 레시피 없음: " + pp); int g = (int)Request(7, 1, Item.L(Item.A(pp), Item.U4((uint)Item.Encode(b).Length))).Body.Int(); if (g != 0 && g != 1) return g; return (int)Request(7, 23, b).Body.Int();
        }
        /// <summary>장비가 서버에 레시피를 달라고 한다(S7F5 또는 S7F25). 서버에 없으면 false.</summary>
        public bool RequestRecipe(string pp, bool formatted)
        {
            if (!RecipeNameOk(pp)) throw new ArgumentException("쓸 수 없는 레시피 이름: " + pp); var r = Request(7, (byte)(formatted ? 25 : 5), Item.A(pp)).Body; if (r == null || r.Count == 0) return false;
            if (r[0].Text != pp) throw new ArgumentException("서버가 다른 레시피를 보냄: " + r[0].Text); byte a = formatted ? SaveFormatted(r) : SaveRecipe(r); if (a != 0) throw new ArgumentException("저장 실패(코드 " + a + ")"); if (formatted) VerifyFormatted(r); return true;
        }

        // ---------------- 장비 쪽에서 바꾼 상수 ----------------
        public void ChangeConstant(long id, object value)
        {
            EcDef e; if (!ecs.TryGetValue(id, out e)) throw new ArgumentException("상수 " + id + " 없음"); byte a = SetConstants(Item.L(Item.L(Id(id), Item.Make(F(e.type), value)))); if (a != 0) throw new ArgumentException("허용 범위를 벗어난 값");
            var d = new Dictionary<long, object>(); foreach (var v in cfg.variables) if (v.builtin == "changedConstant") d[v.id] = id; foreach (var x in cfg.events.Where(x => x.builtin == "constantChanged")) SendEvent(x.id, d);
        }
    }
}
