// 스트립 정보·맵 주고받기(S14F1/F3). 통신 로그에서 확인한 형식이며, 이름과 항목은 고객사마다 다를 수 있다.
using System;
using System.Collections.Generic;
using System.Linq;

namespace GemDriver
{
    public static class Strip
    {
        static Item Pair(string k, Item v) { return Item.L(Item.A(k), v); }
        static Item Get(string type, string id, params string[] attrs) { return Item.L(Item.A(""), Item.A(type), Item.L(Item.A(id)), Item.L(), Item.L(attrs.Select(Item.A))); }
        public static Item LotInfoRequest(string strip) { return Get("LotOperation", strip, "Lot_No", "Dcc", "Operation_Code"); }
        public static Item MapRequest(string strip) { return Get("StripMap", strip, "OriginLocation", "Rows", "Columns", "Block", "CellGrade"); }

        /// <summary>codes: 1행 1열부터 가로 방향으로 rows*cols개</summary>
        public static Item MapUpload(string strip, string operation, byte origin, uint rows, uint cols, uint block, IList<string> codes)
        {
            if (rows == 0 || cols == 0 || rows > 65535 || cols > 65535 || (long)rows * cols != codes.Count) throw new ArgumentException("맵 개수가 행x열과 다름: " + rows + "x" + cols + " / " + codes.Count);
            var cells = new Item[codes.Count]; var empty = Item.A("");
            for (int i = 0; i < cells.Length; i++) cells[i] = Item.L(Item.U2((ushort)(i % cols + 1)), Item.U2((ushort)(i / cols + 1)), empty, Item.A(codes[i]));
            return Item.L(Item.A(""), Item.A("StripMap"), Item.L(Item.A(strip)), Item.L(Pair("Operation_Code", Item.A(operation)), Pair("OriginLocation", Item.U1(origin)),
                Pair("Rows", Item.U4(rows)), Pair("Columns", Item.U4(cols)), Pair("BlockSize", Item.U4(block)), Pair("MapData", Item.L(cells))));
        }
        /// <summary>S14F2/F4 응답을 이름-값으로 푼다. ack 0 = 정상.</summary>
        public static Dictionary<string, object> Parse(Item r)
        {
            r.NeedList(2); var d = new Dictionary<string, object> { { "ack", (int)r[1].NeedList()[0].Int() } }; var attrs = new Dictionary<string, object>();
            if (r[1].Count > 1) d["errors"] = r[1][1].ToJson();
            if (r[0].NeedList().Count > 0)
            {
                d["id"] = r[0][0][0].Text;
                foreach (var a in r[0][0][1].NeedList().Items) { var v = a[1]; attrs[a[0].Text] = v.Type == Fmt.L ? v.ToJson() : v.Type == Fmt.A ? v.Text : v.Count == 1 ? v.Value(0) : Enumerable.Range(0, v.Count).Select(v.Value).ToArray(); }
            }
            d["attrs"] = attrs; return d;
        }
    }
}
