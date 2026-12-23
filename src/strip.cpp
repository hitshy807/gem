#include "strip.hpp"

namespace gem { namespace strip {

static Item pair(const char* k, const Item& v) { return Item::L(Item::A(k), v); }
static Item get(const char* type, const std::string& id, std::initializer_list<const char*> attrs) { std::vector<Item> a; for (auto x : attrs) a.push_back(Item::A(x)); return Item::L(Item::A(""), Item::A(type), Item::L(Item::A(id)), Item::L(), Item::List(a)); }
Item lotInfoRequest(const std::string& s) { return get("LotOperation", s, { "Lot_No", "Dcc", "Operation_Code" }); }
Item mapRequest(const std::string& s) { return get("StripMap", s, { "OriginLocation", "Rows", "Columns", "Block", "CellGrade" }); }
Item mapUpload(const std::string& s, const std::string& operation, int origin, int64 rows, int64 cols, int64 block, const std::vector<std::string>& codes)
{
    if (rows < 1 || cols < 1 || rows > 65535 || cols > 65535 || rows * cols != (int64)codes.size()) throw Error("맵 개수가 행x열과 다름: " + str(rows) + "x" + str(cols) + " / " + str(codes.size())); std::vector<Item> cells; cells.reserve(codes.size()); const Item empty = Item::A("");
    for (std::size_t i = 0; i < codes.size(); i++) cells.push_back(Item::L(Item::U2((int64)i % cols + 1), Item::U2((int64)i / cols + 1), empty, Item::A(codes[i])));
    return Item::L(Item::A(""), Item::A("StripMap"), Item::L(Item::A(s)), Item::L(pair("Operation_Code", Item::A(operation)), pair("OriginLocation", Item::U1(origin)), pair("Rows", Item::U4(rows)), pair("Columns", Item::U4(cols)), pair("BlockSize", Item::U4(block)), pair("MapData", Item::List(cells))));
}
Json parse(const Item& r)
{
    r.needList(2); Json d = Json::object({ { "ack", r[1].needList()[0].integer() } }), attrs = Json::object(); if (r[1].count() > 1) d.set("errors", r[1][1].toJson());
    if (r[0].needList().count() > 0) { d.set("id", r[0][0][0].text()); for (const auto& a : r[0][0][1].needList().items()) { const Item& v = a[1]; Json j; if (v.isList()) j = v.toJson(); else if (isText(v.type())) j = v.text(); else if (v.count() == 1) j = v.value(0); else { j = Json::array(); for (int i = 0; i < v.count(); i++) j.add(v.value(i)); } attrs.set(a[0].text(), j); } } return d.set("attrs", attrs);
}

} }
