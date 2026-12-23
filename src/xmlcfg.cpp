// xmlcfg.cpp - 設定檔（XML）讀寫實作
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#include "xmlcfg.h"
#include <map>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

std::string XmlEscape(const std::string& s) {
    std::string o;
    for (unsigned char ch : s) {
        switch (ch) {
        case '&': o += "&amp;"; break;
        case '<': o += "&lt;"; break;
        case '>': o += "&gt;"; break;
        case '"': o += "&quot;"; break;
        case '\'': o += "&apos;"; break;
        default:
            if (ch < 0x20 && ch != '\t' && ch != '\n' && ch != '\r') break;  // XML 1.0 不允許的控制字元
            o += (char)ch;
        }
    }
    return o;
}

static std::string HexOf(COLORREF c) {
    char b[16];
    snprintf(b, sizeof b, "#%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    return b;
}
static bool ParseHex(const std::string& s, COLORREF& out) {
    if (s.size() != 7 || s[0] != '#') return false;
    for (size_t i = 1; i < 7; i++) if (!isxdigit((unsigned char)s[i])) return false;
    unsigned v = (unsigned)strtoul(s.c_str() + 1, nullptr, 16);
    out = RGB((v >> 16) & 255, (v >> 8) & 255, v & 255);
    return true;
}

std::string ConfigToXml(const Config& g) {
    char b[512];
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<config version=\"3\">\n";
    if (g.hasPos) snprintf(b, sizeof b, "  <window x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fullscreen=\"%d\"/>\n",
                           g.x, g.y, g.w, g.h, g.fullscreen ? 1 : 0);
    else snprintf(b, sizeof b, "  <window width=\"%d\" height=\"%d\" fullscreen=\"%d\"/>\n", g.w, g.h, g.fullscreen ? 1 : 0);
    x += b;
    const Theme& t = kThemes[g.theme >= 0 && g.theme < kThemeCount ? g.theme : 0];
    x += "  <theme name=\"" + XmlEscape(WideToUtf8(t.name)) + "\"/>\n";
    if (g.digit >= 1 && g.digit <= kDigitStyleCount) {  // 預設（跟隨主題）不寫入
        snprintf(b, sizeof b, "  <digits style=\"%d\"/>\n", g.digit);
        x += b;
    }
    if (g.fg != DigitDefaultFg(g.theme, g.digit) || g.bg != t.bg)  // 只有自訂顏色時才寫入
        x += "  <display foreground=\"" + HexOf(g.fg) + "\" background=\"" + HexOf(g.bg) + "\"/>\n";
    snprintf(b, sizeof b, "  <sound mute=\"%d\"/>\n  <counters count=\"%d\" active=\"%d\">\n", g.mute ? 1 : 0, g.count, g.active + 1);
    x += b;
    for (int i = 0; i < kMaxCounters; i++) {
        snprintf(b, sizeof b, "    <counter index=\"%d\" hours=\"%d\" minutes=\"%d\" seconds=\"%d\">", i + 1, g.c[i].h, g.c[i].m, g.c[i].s);
        x += b;
        x += XmlEscape(WideToUtf8(g.c[i].label));
        x += "</counter>\n";
    }
    x += "  </counters>\n</config>\n";
    return x;
}

namespace {
struct Node {
    std::string name, text;
    std::map<std::string, std::string> attr;
    std::vector<Node> kids;
};

void PutUtf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += (char)cp;
    else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 63)); }
    else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
}

bool Unescape(const std::string& in, std::string& out) {
    for (size_t i = 0; i < in.size();) {
        if (in[i] != '&') { out += in[i++]; continue; }
        size_t e = in.find(';', i);
        if (e == std::string::npos) return false;
        std::string ent = in.substr(i + 1, e - i - 1);
        if (ent == "amp") out += '&';
        else if (ent == "lt") out += '<';
        else if (ent == "gt") out += '>';
        else if (ent == "quot") out += '"';
        else if (ent == "apos") out += '\'';
        else if (ent.size() > 1 && ent[0] == '#') {
            bool hex = ent[1] == 'x' || ent[1] == 'X';
            const char* p = ent.c_str() + (hex ? 2 : 1);
            char* end = nullptr;
            unsigned long cp = strtoul(p, &end, hex ? 16 : 10);
            if (end == p || *end || cp == 0 || cp > 0x10FFFF) return false;
            PutUtf8(out, (unsigned)cp);
        } else return false;
        i = e + 1;
    }
    return true;
}

struct Parser {
    const std::string& s;
    size_t i = 0;
    int depth = 0;
    explicit Parser(const std::string& str) : s(str) {}
    void ws() { while (i < s.size() && isspace((unsigned char)s[i])) i++; }
    bool starts(const char* t) const { return s.compare(i, strlen(t), t) == 0; }
    bool misc() {
        for (;;) {
            ws();
            if (starts("<?")) { size_t e = s.find("?>", i); if (e == std::string::npos) return false; i = e + 2; }
            else if (starts("<!--")) { size_t e = s.find("-->", i); if (e == std::string::npos) return false; i = e + 3; }
            else return true;
        }
    }
    bool name(std::string& n) {
        size_t b = i;
        while (i < s.size() && (isalnum((unsigned char)s[i]) || s[i] == '_' || s[i] == '-' || s[i] == ':' || s[i] == '.')) i++;
        n = s.substr(b, i - b);
        return !n.empty();
    }
    bool elem(Node& n) {
        if (depth > 16 || i >= s.size() || s[i] != '<') return false;
        i++;
        if (!name(n.name)) return false;
        for (;;) {
            ws();
            if (i >= s.size()) return false;
            if (s[i] == '/') { if (!starts("/>")) return false; i += 2; return true; }
            if (s[i] == '>') { i++; break; }
            std::string an;
            if (!name(an)) return false;
            ws();
            if (i >= s.size() || s[i] != '=') return false;
            i++; ws();
            if (i >= s.size() || (s[i] != '"' && s[i] != '\'')) return false;
            char q = s[i++];
            size_t e = s.find(q, i);
            if (e == std::string::npos) return false;
            std::string v;
            if (!Unescape(s.substr(i, e - i), v)) return false;
            n.attr[an] = v;
            i = e + 1;
        }
        for (;;) {
            if (i >= s.size()) return false;
            if (s[i] == '<') {
                if (starts("</")) {
                    i += 2;
                    std::string en;
                    if (!name(en) || en != n.name) return false;
                    ws();
                    if (i >= s.size() || s[i] != '>') return false;
                    i++;
                    return true;
                }
                if (starts("<!--")) { size_t e = s.find("-->", i); if (e == std::string::npos) return false; i = e + 3; continue; }
                Node k;
                depth++;
                bool ok = elem(k);
                depth--;
                if (!ok) return false;
                n.kids.push_back(k);
            } else {
                size_t e = s.find('<', i);
                if (e == std::string::npos) return false;
                if (!Unescape(s.substr(i, e - i), n.text)) return false;
                i = e;
            }
        }
    }
};

const Node* Child(const Node& n, const char* name) {
    for (const Node& k : n.kids) if (k.name == name) return &k;
    return nullptr;
}
int GetInt(const Node* n, const char* key, int def, int lo, int hi) {
    if (!n) return def;
    auto it = n->attr.find(key);
    if (it == n->attr.end()) return def;
    char* end = nullptr;
    long v = strtol(it->second.c_str(), &end, 10);
    if (end == it->second.c_str() || *end) return def;
    return v < lo ? lo : (v > hi ? hi : (int)v);
}
}  // namespace

bool XmlToConfig(const std::string& xmlIn, Config& out) {
    std::string xml = xmlIn;
    if (xml.size() >= 3 && (unsigned char)xml[0] == 0xEF && (unsigned char)xml[1] == 0xBB && (unsigned char)xml[2] == 0xBF) xml.erase(0, 3);
    Parser p(xml);
    Node root;
    if (!p.misc() || !p.elem(root) || !p.misc() || p.i != xml.size() || root.name != "config") return false;

    Config g;
    // 舊版（version < 3）設定檔的組別資料不沿用，改用內建四組（2／5／10／15 分鐘）
    const bool keepCounters = GetInt(&root, "version", 1, 1, 9999) >= 3;
    if (const Node* w = Child(root, "window")) {
        g.hasPos = w->attr.count("x") && w->attr.count("y");
        g.x = GetInt(w, "x", 0, -32000, 32000);
        g.y = GetInt(w, "y", 0, -32000, 32000);
        g.w = GetInt(w, "width", g.w, 200, 20000);
        g.h = GetInt(w, "height", g.h, 200, 20000);
        g.fullscreen = GetInt(w, "fullscreen", 0, 0, 1) != 0;
    }
    const Node* theme = Child(root, "theme");
    bool known = false;
    if (theme) {
        auto n = theme->attr.find("name");
        const int idx = n == theme->attr.end() ? -1 : FindTheme(Utf8ToWide(n->second));
        known = idx >= 0;
        if (known) g.theme = idx;  // 未知名稱維持預設主題
    }
    const int ds = GetInt(Child(root, "digits"), "style", 0, 0, kDigitStyleCount + 1);
    g.digit = ds <= kDigitStyleCount ? ds : 0;  // 超出範圍視為跟隨主題
    g.fg = DigitDefaultFg(g.theme, g.digit);
    g.bg = kThemes[g.theme].bg;
    if (const Node* d = Child(root, "display")) {
        // 無 <theme> 的舊檔：以舊版預設色為基準，仍是舊預設色就改跟隨主題
        const COLORREF oldFg = RGB(255, 209, 102), oldBg = RGB(15, 30, 54);
        COLORREF fg = theme ? g.fg : oldFg, bg = theme ? g.bg : oldBg;
        auto f = d->attr.find("foreground");
        auto b = d->attr.find("background");
        if (f != d->attr.end()) ParseHex(f->second, fg);
        if (b != d->attr.end()) ParseHex(b->second, bg);
        if (theme ? known : (fg != oldFg || bg != oldBg)) { g.fg = fg; g.bg = bg; }
    }
    g.mute = GetInt(Child(root, "sound"), "mute", 0, 0, 1) != 0;
    if (const Node* cs = keepCounters ? Child(root, "counters") : nullptr) {
        g.count = GetInt(cs, "count", g.count, 1, kMaxCounters);
        g.active = GetInt(cs, "active", 1, 1, kMaxCounters) - 1;
        if (g.active >= g.count) g.active = g.count - 1;
        for (const Node& k : cs->kids) {
            if (k.name != "counter") continue;
            int idx = GetInt(&k, "index", 0, 0, kMaxCounters);
            if (idx < 1) continue;
            CounterCfg& c = g.c[idx - 1];
            c.h = GetInt(&k, "hours", c.h, 0, 99);
            c.m = GetInt(&k, "minutes", c.m, 0, 59);
            c.s = GetInt(&k, "seconds", c.s, 0, 59);
            c.label = Utf8ToWide(k.text);
        }
    }
    out = g;
    return true;
}

CfgLoad LoadConfigFile(const std::wstring& path, Config& cfg) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        const DWORD err = GetLastError();
        return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND ? CfgLoad::Rebuild : CfgLoad::Unreadable;
    }
    LARGE_INTEGER sz;
    std::string buf;
    bool ok = GetFileSizeEx(f, &sz) != 0;
    const bool tooBig = ok && sz.QuadPart >= (1 << 20);
    if (ok && !tooBig) {
        buf.resize((size_t)sz.QuadPart);
        DWORD rd = 0;
        ok = (buf.empty() || ReadFile(f, &buf[0], (DWORD)buf.size(), &rd, nullptr)) && rd == buf.size();
    }
    CloseHandle(f);
    if (!ok) return CfgLoad::Unreadable;
    return !tooBig && XmlToConfig(buf, cfg) ? CfgLoad::Ok : CfgLoad::Rebuild;
}

std::wstring ConfigPathForExe(const std::wstring& exePath) {
    const size_t slash = exePath.find_last_of(L"\\/"), dot = exePath.find_last_of(L'.');
    const bool hasExt = dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash);  // 目錄名稱中的點不算
    return (hasExt ? exePath.substr(0, dot) : exePath) + L".xml";
}

CfgLoad LoadConfigOrLegacy(const std::wstring& path, const std::wstring& legacy, Config& cfg) {
    const CfgLoad r = LoadConfigFile(path, cfg);
    if (r != CfgLoad::Rebuild || GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return r;
    const CfgLoad old = LoadConfigFile(legacy, cfg);
    if (old == CfgLoad::Ok) SaveConfigFile(path, cfg);
    return old;
}

bool SaveConfigFile(const std::wstring& path, const Config& cfg) {
    std::string x = ConfigToXml(cfg);
    std::wstring tmp = path + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    bool ok = WriteFile(f, x.data(), (DWORD)x.size(), &wr, nullptr) && wr == x.size();
    CloseHandle(f);
    if (!ok || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}
