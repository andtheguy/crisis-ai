#include "markdown.h"
#include "theme.h"
#include "widgets.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <cctype>
#include <cstring>
#include <unordered_set>
#include <vector>

namespace crisis::md {
using namespace theme;

namespace {

// ---------------------------------------------------------------- inline layout
enum Style : unsigned { kPlain = 0, kBold = 1, kItalic = 2, kCode = 4, kLink = 8 };
struct Span { std::string text; unsigned style; std::string url; };

std::vector<Span> ParseInline(const std::string& s) {
    std::vector<Span> out;
    std::string cur;
    unsigned style = kPlain;
    auto flush = [&] { if (!cur.empty()) { out.push_back({ cur, style, {} }); cur.clear(); } };
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '\\' && i + 1 < s.size() && strchr("\\`*_[]()#+-.!|", s[i + 1])) { cur += s[++i]; continue; }
        if (c == '`') {
            size_t end = s.find('`', i + 1);
            if (end != std::string::npos) {
                flush();
                out.push_back({ s.substr(i + 1, end - i - 1), style | kCode, {} });
                i = end;
                continue;
            }
        }
        if ((c == '*' || c == '_') && i + 1 < s.size() && s[i + 1] == c) {
            flush(); style ^= kBold; ++i; continue;
        }
        if (c == '*' || (c == '_' && (i == 0 || !isalnum((unsigned char)s[i - 1])))) {
            // single emphasis marker: only toggle if a closing marker exists (avoids "2 * 3" italics)
            bool closing = (style & kItalic) != 0;
            if (closing || s.find(c, i + 1) != std::string::npos) {
                if (!(i + 1 < s.size() && s[i + 1] == ' ' && !closing)) { flush(); style ^= kItalic; continue; }
            }
        }
        if (c == '[') {
            size_t close = s.find(']', i + 1);
            if (close != std::string::npos && close + 1 < s.size() && s[close + 1] == '(') {
                size_t pend = s.find(')', close + 2);
                if (pend != std::string::npos) {
                    flush();
                    out.push_back({ s.substr(i + 1, close - i - 1), style | kLink, s.substr(close + 2, pend - close - 2) });
                    i = pend;
                    continue;
                }
            }
        }
        cur += c;
    }
    flush();
    return out;
}

ImFont* FontFor(unsigned style) {
    Fonts& f = GetFonts();
    if (style & kCode) return f.mono;
    if ((style & kBold) && f.bodyBold) return f.bodyBold;
    if ((style & kItalic) && f.italic) return f.italic;
    return f.body;
}

// Lays out spans with word wrapping between [x0, x1]; returns height used.
void RenderSpans(const std::vector<Span>& spans, float scale = 1.f, ImU32 baseColor = kText, float indent = 0.f) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float x0 = origin.x + indent;
    float x1 = origin.x + ImGui::GetContentRegionAvail().x;
    float baseSize = GetFonts().body->LegacySize * scale;
    float lineH = baseSize * 1.5f;
    float x = x0, y = origin.y;
    int linkIdx = 0;
    for (const Span& sp : spans) {
        ImFont* font = FontFor(sp.style);
        float size = (sp.style & kCode) ? baseSize * 0.92f : baseSize;
        ImU32 col = (sp.style & kLink) ? Rgb(0xA4, 0x96, 0xEC) : (sp.style & kCode) ? Rgb(0xE6, 0xE1, 0xFA) : baseColor;
        // split into words keeping trailing spaces
        size_t i = 0;
        while (i < sp.text.size()) {
            size_t j = i;
            while (j < sp.text.size() && sp.text[j] != ' ') ++j;
            while (j < sp.text.size() && sp.text[j] == ' ') ++j;
            std::string word = sp.text.substr(i, j - i);
            i = j;
            ImVec2 ws = font->CalcTextSizeA(size, FLT_MAX, 0.f, word.c_str());
            std::string trimmed = word;
            while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
            float wTrim = font->CalcTextSizeA(size, FLT_MAX, 0.f, trimmed.c_str()).x;
            if (x + wTrim > x1 && x > x0) { x = x0; y += lineH; }
            // very long token (URL, path): hard-break by characters
            while (wTrim > x1 - x0 && !trimmed.empty()) {
                size_t n = trimmed.size();
                while (n > 1 && font->CalcTextSizeA(size, FLT_MAX, 0.f, trimmed.c_str(), trimmed.c_str() + n).x > x1 - x) --n;
                dl->AddText(font, size, ImVec2(x, y + (lineH - size) * 0.5f), col, trimmed.c_str(), trimmed.c_str() + n);
                trimmed.erase(0, n); word.erase(0, n);
                x = x0; y += lineH;
                wTrim = font->CalcTextSizeA(size, FLT_MAX, 0.f, trimmed.c_str()).x;
                ws = font->CalcTextSizeA(size, FLT_MAX, 0.f, word.c_str());
            }
            float ty = y + (lineH - size) * 0.5f;
            if (sp.style & kCode) {
                dl->AddRectFilled(ImVec2(x - 3, ty - 2), ImVec2(x + wTrim + 3, ty + size + 2), Rgb(0x26, 0x24, 0x33), 4.f);
            }
            dl->AddText(font, size, ImVec2(x, ty), col, word.c_str());
            if (sp.style & kLink) {
                dl->AddLine(ImVec2(x, ty + size + 1), ImVec2(x + wTrim, ty + size + 1), Rgb(0xA4, 0x96, 0xEC, 0x90));
                ImRect r(ImVec2(x, ty), ImVec2(x + wTrim, ty + size));
                if (ImGui::IsMouseHoveringRect(r.Min, r.Max)) {
                    ImGui::SetTooltip("%s\n(click to copy link)", sp.url.c_str());
                    if (ImGui::IsMouseClicked(0)) ImGui::SetClipboardText(sp.url.c_str());
                }
                ++linkIdx;
            }
            x += ws.x;
        }
    }
    float h = (y - origin.y) + lineH;
    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, h));
}

// ---------------------------------------------------------------- syntax highlighting
const std::unordered_set<std::string>& Keywords(const std::string& lang) {
    static const std::unordered_set<std::string> cpp = { "alignas","alignof","auto","bool","break","case","catch","char","class","const","constexpr","consteval","constinit","continue","co_await","co_return","co_yield","decltype","default","delete","do","double","else","enum","explicit","export","extern","false","float","for","friend","goto","if","inline","int","long","mutable","namespace","new","noexcept","nullptr","operator","override","private","protected","public","register","reinterpret_cast","return","short","signed","sizeof","static","static_assert","static_cast","dynamic_cast","const_cast","struct","switch","template","this","thread_local","throw","true","try","typedef","typename","union","unsigned","using","virtual","void","volatile","while","final","concept","requires","size_t","uint8_t","uint16_t","uint32_t","uint64_t","int8_t","int16_t","int32_t","int64_t","NTSTATUS","DWORD","HANDLE","BOOL","PVOID","ULONG","std" };
    static const std::unordered_set<std::string> cs = { "abstract","as","async","await","base","bool","break","byte","case","catch","char","checked","class","const","continue","decimal","default","delegate","do","double","else","enum","event","explicit","extern","false","finally","fixed","float","for","foreach","get","goto","if","implicit","in","init","int","interface","internal","is","lock","long","namespace","new","null","object","operator","out","override","params","partial","private","protected","public","readonly","record","ref","return","sbyte","sealed","set","short","sizeof","stackalloc","static","string","struct","switch","this","throw","true","try","typeof","uint","ulong","unchecked","unsafe","ushort","using","var","virtual","void","volatile","when","where","while","yield" };
    static const std::unordered_set<std::string> py = { "False","None","True","and","as","assert","async","await","break","class","continue","def","del","elif","else","except","finally","for","from","global","if","import","in","is","lambda","match","case","nonlocal","not","or","pass","raise","return","try","while","with","yield","self","print","len","range","str","int","float","dict","list","set","tuple" };
    static const std::unordered_set<std::string> js = { "async","await","break","case","catch","class","const","continue","debugger","default","delete","do","else","export","extends","false","finally","for","function","if","import","in","instanceof","interface","let","new","null","return","super","switch","this","throw","true","try","type","typeof","undefined","var","void","while","yield","from","of","enum","implements","readonly","string","number","boolean","any" };
    static const std::unordered_set<std::string> rust = { "as","async","await","break","const","continue","crate","dyn","else","enum","extern","false","fn","for","if","impl","in","let","loop","match","mod","move","mut","pub","ref","return","self","Self","static","struct","super","trait","true","type","unsafe","use","where","while","i32","i64","u8","u32","u64","usize","f32","f64","bool","str","String","Vec","Option","Result" };
    static const std::unordered_set<std::string> go = { "break","case","chan","const","continue","default","defer","else","fallthrough","for","func","go","goto","if","import","interface","map","package","range","return","select","struct","switch","type","var","nil","true","false","string","int","error","byte" };
    static const std::unordered_set<std::string> shell = { "if","then","else","elif","fi","for","while","do","done","case","esac","function","in","echo","export","local","return","cd","set","param","foreach","Write-Host","Get-ChildItem","New-Item" };
    static const std::unordered_set<std::string> sql = { "SELECT","FROM","WHERE","INSERT","INTO","VALUES","UPDATE","SET","DELETE","CREATE","TABLE","INDEX","JOIN","LEFT","RIGHT","INNER","ON","AND","OR","NOT","NULL","PRIMARY","KEY","ORDER","BY","GROUP","LIMIT","AS","select","from","where","insert","into","values","update","set","delete","create","table","join","on","and","or","not","null","order","by","group","limit","as" };
    static const std::unordered_set<std::string> none;
    if (lang == "cpp" || lang == "c++" || lang == "c" || lang == "h" || lang == "hpp" || lang == "cc" || lang == "java" || lang == "hlsl" || lang == "glsl") return cpp;
    if (lang == "cs" || lang == "csharp" || lang == "c#") return cs;
    if (lang == "py" || lang == "python") return py;
    if (lang == "js" || lang == "javascript" || lang == "ts" || lang == "typescript" || lang == "jsx" || lang == "tsx") return js;
    if (lang == "rs" || lang == "rust") return rust;
    if (lang == "go") return go;
    if (lang == "sh" || lang == "bash" || lang == "shell" || lang == "ps1" || lang == "powershell" || lang == "bat" || lang == "cmd") return shell;
    if (lang == "sql") return sql;
    return none;
}

bool HashComments(const std::string& l) {
    return l == "py" || l == "python" || l == "sh" || l == "bash" || l == "shell" || l == "ps1" || l == "powershell" ||
           l == "cmake" || l == "yaml" || l == "yml" || l == "toml" || l == "ini" || l == "rb" || l == "ruby";
}

constexpr ImU32 kSynKeyword = Rgb(0xB4, 0xA6, 0xF2);
constexpr ImU32 kSynString  = Rgb(0x9C, 0xD6, 0x8E);
constexpr ImU32 kSynComment = Rgb(0x6C, 0x6C, 0x78);
constexpr ImU32 kSynNumber  = Rgb(0xE8, 0xB6, 0x6E);
constexpr ImU32 kSynFunc    = Rgb(0x82, 0xAA, 0xFF);
constexpr ImU32 kSynPre     = Rgb(0xF0, 0x8A, 0x9A);
constexpr ImU32 kSynPlain   = Rgb(0xDC, 0xDC, 0xE2);

void Emit(const std::string& s, ImU32 col) {
    if (s.empty()) return;
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::TextUnformatted(s.c_str());
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 0);
}

} // namespace

void HighlightLine(const std::string& line, const std::string& lang, bool& inBlock) {
    const auto& kw = Keywords(lang);
    bool hash = HashComments(lang);
    bool slashes = !hash && lang != "json" && lang != "md" && lang != "text" && lang != "";
    size_t i = 0, n = line.size();
    if (inBlock) {
        size_t end = line.find("*/");
        if (end == std::string::npos) { Emit(line, kSynComment); ImGui::NewLine(); return; }
        Emit(line.substr(0, end + 2), kSynComment); i = end + 2; inBlock = false;
    }
    // preprocessor line
    size_t first = line.find_first_not_of(" \t");
    if (first != std::string::npos && line[first] == '#' && !hash && slashes) { Emit(line, kSynPre); ImGui::NewLine(); return; }
    std::string plain;
    auto flush = [&] { Emit(plain, kSynPlain); plain.clear(); };
    while (i < n) {
        char c = line[i];
        if (slashes && c == '/' && i + 1 < n && line[i + 1] == '/') { flush(); Emit(line.substr(i), kSynComment); i = n; break; }
        if (slashes && c == '/' && i + 1 < n && line[i + 1] == '*') {
            flush();
            size_t end = line.find("*/", i + 2);
            if (end == std::string::npos) { Emit(line.substr(i), kSynComment); inBlock = true; i = n; break; }
            Emit(line.substr(i, end + 2 - i), kSynComment); i = end + 2; continue;
        }
        if (hash && c == '#') { flush(); Emit(line.substr(i), kSynComment); i = n; break; }
        if (lang == "sql" && c == '-' && i + 1 < n && line[i + 1] == '-') { flush(); Emit(line.substr(i), kSynComment); i = n; break; }
        if (c == '"' || c == '\'' || (c == '`' && (lang == "js" || lang == "ts" || lang == "javascript" || lang == "typescript"))) {
            flush();
            size_t j = i + 1;
            while (j < n && line[j] != c) { if (line[j] == '\\') ++j; ++j; }
            j = j < n ? j + 1 : n;
            Emit(line.substr(i, j - i), kSynString); i = j; continue;
        }
        if (isdigit((unsigned char)c) && (i == 0 || (!isalnum((unsigned char)line[i - 1]) && line[i - 1] != '_'))) {
            flush();
            size_t j = i;
            while (j < n && (isalnum((unsigned char)line[j]) || line[j] == '.' || line[j] == '\'')) ++j;
            Emit(line.substr(i, j - i), kSynNumber); i = j; continue;
        }
        if (isalpha((unsigned char)c) || c == '_') {
            size_t j = i;
            while (j < n && (isalnum((unsigned char)line[j]) || line[j] == '_' || (lang.find("ps") == 0 && line[j] == '-'))) ++j;
            std::string word = line.substr(i, j - i);
            size_t k = j; while (k < n && line[k] == ' ') ++k;
            if (kw.count(word)) { flush(); Emit(word, kSynKeyword); }
            else if (k < n && line[k] == '(' && !kw.empty()) { flush(); Emit(word, kSynFunc); }
            else plain += word;
            i = j; continue;
        }
        plain += c; ++i;
    }
    flush();
    ImGui::NewLine();
}

namespace {

void RenderCodeBlock(const std::vector<std::string>& lines, const std::string& lang, const char* id, int blockIdx) {
    ImGui::PushID(blockIdx);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float header = 30.f;
    ImFont* mono = GetFonts().mono;
    float lineH = mono->LegacySize + 4.f;
    float bodyH = lines.size() * lineH + 18.f;
    bool longest = false;
    float maxW = 0;
    for (auto& l : lines) maxW = ImMax(maxW, mono->CalcTextSizeA(mono->LegacySize, FLT_MAX, 0, l.c_str()).x);
    longest = maxW > w - 28.f;
    if (longest) bodyH += ImGui::GetStyle().ScrollbarSize;

    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + header + bodyH), Rgb(0x12, 0x12, 0x16), 10.f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + header + bodyH), Rgb(0x26, 0x26, 0x2D), 10.f);
    dl->AddLine(ImVec2(p.x, p.y + header), ImVec2(p.x + w, p.y + header), Rgb(0x22, 0x22, 0x28));
    PushFont(GetFonts().caption);
    dl->AddText(ImVec2(p.x + 14, p.y + (header - ImGui::GetFontSize()) * 0.5f), kTextDim, lang.empty() ? "code" : lang.c_str());
    // copy button
    const char* label = icon::Copy;
    ImGuiID copiedId = ImGui::GetID("##copied");
    float copiedT = ImGui::GetStateStorage()->GetFloat(copiedId, -100.f);
    bool showCopied = ImGui::GetTime() - copiedT < 1.5;
    char btn[64]; snprintf(btn, sizeof(btn), "%s %s", label, showCopied ? "Copied" : "Copy");
    ImVec2 bs = ImGui::CalcTextSize(btn);
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - bs.x - 22, p.y + 4));
    if (ImGui::InvisibleButton("##copy", ImVec2(bs.x + 14, header - 8))) {
        std::string all;
        for (size_t i = 0; i < lines.size(); ++i) { all += lines[i]; if (i + 1 < lines.size()) all += '\n'; }
        ImGui::SetClipboardText(all.c_str());
        ImGui::GetStateStorage()->SetFloat(copiedId, (float)ImGui::GetTime());
    }
    bool hov = ImGui::IsItemHovered();
    dl->AddText(ImVec2(p.x + w - bs.x - 15, p.y + (header - bs.y) * 0.5f), showCopied ? kOk : (hov ? kText : kTextDim), btn);
    PopFont();

    ImGui::SetCursorScreenPos(ImVec2(p.x + 14, p.y + header + 9));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::BeginChild("##code", ImVec2(w - 28, bodyH - 18), ImGuiChildFlags_None,
                      ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    PushFont(mono);
    bool inBlock = false;
    for (auto& l : lines) HighlightLine(l, lang, inBlock);
    PopFont();
    // let vertical wheel scroll the chat, but shift+wheel scroll code horizontally
    if (ImGui::IsWindowHovered() && ImGui::GetIO().KeyShift && ImGui::GetIO().MouseWheel != 0)
        ImGui::SetScrollX(ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * 60.f);
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + header + bodyH + 10));
    ImGui::Dummy(ImVec2(w, 0));
    ImGui::PopID();
}

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r");
    return s.substr(a, b - a + 1);
}

bool IsTableSep(const std::string& l) {
    std::string t = Trim(l);
    if (t.empty() || t.find('-') == std::string::npos) return false;
    for (char c : t) if (!strchr("|-: ", c)) return false;
    return t.find('|') != std::string::npos;
}

std::vector<std::string> SplitRow(const std::string& l) {
    std::string t = Trim(l);
    if (!t.empty() && t.front() == '|') t.erase(0, 1);
    if (!t.empty() && t.back() == '|') t.pop_back();
    std::vector<std::string> cells;
    std::string cur;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '\\' && i + 1 < t.size() && t[i + 1] == '|') { cur += '|'; ++i; continue; }
        if (t[i] == '|') { cells.push_back(Trim(cur)); cur.clear(); } else cur += t[i];
    }
    cells.push_back(Trim(cur));
    return cells;
}

} // namespace

void Render(const std::string& text, const char* idSeed, bool streaming) {
    ImGui::PushID(idSeed);
    std::vector<std::string> lines;
    {
        size_t s = 0;
        while (s <= text.size()) {
            size_t e = text.find('\n', s);
            if (e == std::string::npos) { lines.push_back(text.substr(s)); break; }
            lines.push_back(text.substr(s, e - s));
            s = e + 1;
        }
    }
    int codeIdx = 0;
    std::string para;
    auto flushPara = [&] {
        if (!para.empty()) { RenderSpans(ParseInline(para)); ImGui::Dummy(ImVec2(0, 4)); para.clear(); }
    };
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& raw = lines[i];
        std::string t = Trim(raw);
        // fenced code
        if (t.rfind("```", 0) == 0 || t.rfind("~~~", 0) == 0) {
            flushPara();
            std::string fence = t.substr(0, 3);
            std::string lang = Trim(t.substr(3));
            for (auto& ch : lang) ch = (char)tolower((unsigned char)ch);
            std::vector<std::string> code;
            size_t j = i + 1;
            for (; j < lines.size(); ++j) {
                if (Trim(lines[j]).rfind(fence, 0) == 0) break;
                std::string cl = lines[j];
                if (!cl.empty() && cl.back() == '\r') cl.pop_back();
                // expand tabs for monospace alignment
                std::string ex; for (char ch : cl) { if (ch == '\t') ex += "    "; else ex += ch; }
                code.push_back(ex);
            }
            RenderCodeBlock(code, lang, idSeed, codeIdx++);
            i = j;  // skip closing fence (or end if unterminated while streaming)
            continue;
        }
        if (t.empty()) { flushPara(); continue; }
        // headings
        if (t[0] == '#') {
            size_t lvl = 0; while (lvl < t.size() && t[lvl] == '#') ++lvl;
            if (lvl <= 6 && lvl < t.size() && t[lvl] == ' ') {
                flushPara();
                ImGui::Dummy(ImVec2(0, lvl <= 2 ? 6.f : 2.f));
                float scale = lvl == 1 ? 1.45f : lvl == 2 ? 1.25f : 1.1f;
                auto spans = ParseInline(t.substr(lvl + 1));
                for (auto& s : spans) s.style |= kBold;
                RenderSpans(spans, scale);
                continue;
            }
        }
        // horizontal rule
        if (t == "---" || t == "***" || t == "___") {
            flushPara();
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y + 8), ImVec2(p.x + ImGui::GetContentRegionAvail().x, p.y + 8), kBorder);
            ImGui::Dummy(ImVec2(0, 16));
            continue;
        }
        // table
        if (t.find('|') != std::string::npos && i + 1 < lines.size() && IsTableSep(lines[i + 1])) {
            flushPara();
            auto header = SplitRow(t);
            std::vector<std::vector<std::string>> rows;
            size_t j = i + 2;
            for (; j < lines.size() && Trim(lines[j]).find('|') != std::string::npos; ++j) rows.push_back(SplitRow(lines[j]));
            int cols = (int)header.size();
            char tid[32]; snprintf(tid, sizeof(tid), "##tbl%zu", i);
            if (cols > 0 && ImGui::BeginTable(tid, cols, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                for (auto& h : header) ImGui::TableSetupColumn(h.c_str());
                ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
                for (int c = 0; c < cols; ++c) {
                    ImGui::TableSetColumnIndex(c);
                    auto sp = ParseInline(header[c]); for (auto& s : sp) s.style |= kBold;
                    RenderSpans(sp);
                }
                for (auto& r : rows) {
                    ImGui::TableNextRow();
                    for (int c = 0; c < cols; ++c) {
                        ImGui::TableSetColumnIndex(c);
                        if (c < (int)r.size()) RenderSpans(ParseInline(r[c]));
                    }
                }
                ImGui::EndTable();
            }
            ImGui::Dummy(ImVec2(0, 6));
            i = j - 1;
            continue;
        }
        // blockquote
        if (t[0] == '>') {
            flushPara();
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::Indent(16);
            RenderSpans(ParseInline(Trim(t.substr(1))), 1.f, kTextDim);
            ImGui::Unindent(16);
            ImVec2 e = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x + 2, p.y + 2), ImVec2(p.x + 5, e.y - 6), kAccent, 2.f);
            continue;
        }
        // lists
        size_t lead = raw.find_first_not_of(' ');
        int depth = (int)(lead == std::string::npos ? 0 : lead / 2);
        bool bullet = t.size() > 2 && (t[0] == '-' || t[0] == '*' || t[0] == '+') && t[1] == ' ';
        size_t numEnd = 0;
        while (numEnd < t.size() && isdigit((unsigned char)t[numEnd])) ++numEnd;
        bool numbered = numEnd > 0 && numEnd + 1 < t.size() && (t[numEnd] == '.' || t[numEnd] == ')') && t[numEnd + 1] == ' ';
        if (bullet || numbered) {
            flushPara();
            float indent = 8.f + depth * 20.f;
            ImVec2 p = ImGui::GetCursorScreenPos();
            float lineH = GetFonts().body->LegacySize * 1.5f;
            std::string body = bullet ? t.substr(2) : t.substr(numEnd + 2);
            // task list checkbox
            bool task = body.rfind("[ ] ", 0) == 0 || body.rfind("[x] ", 0) == 0 || body.rfind("[X] ", 0) == 0;
            if (bullet && !task) {
                ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + indent + 3, p.y + lineH * 0.5f), 2.5f, kTextDim);
            } else if (numbered) {
                std::string num = t.substr(0, numEnd + 1);
                ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + indent - 4, p.y + (lineH - ImGui::GetFontSize()) * 0.5f), kTextDim, num.c_str());
            }
            if (task) {
                bool done = body[1] != ' ';
                ImVec2 b(p.x + indent - 2, p.y + lineH * 0.5f - 6);
                ImGui::GetWindowDrawList()->AddRect(b, ImVec2(b.x + 12, b.y + 12), kTextDim, 3.f);
                if (done) ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(b.x + 3, b.y + 3), ImVec2(b.x + 9, b.y + 9), kAccent, 2.f);
                body = body.substr(4);
            }
            RenderSpans(ParseInline(body), 1.f, kText, indent + 18.f);
            continue;
        }
        if (!para.empty()) para += ' ';
        para += t;
    }
    flushPara();
    if (streaming) {
        // blinking caret after streamed text
        ImVec2 p = ImGui::GetItemRectMax();
        float a = 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 6.f);
        ImVec2 c = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(c.x, c.y - 4), ImVec2(c.x + 8, c.y - 2), ImGui::GetColorU32(ImVec4(0.47f, 0.39f, 0.81f, a)), 1.f);
        (void)p;
    }
    ImGui::PopID();
}

} // namespace crisis::md
