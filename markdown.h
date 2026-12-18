// Crisis AI - Markdown renderer for chat messages (CommonMark subset) with code highlighting.
#pragma once
#include <string>

namespace crisis::md {

// Renders `text` at the current cursor, wrapping to the available width.
// `idSeed` keeps widget IDs (copy buttons, code scroll regions) stable per message.
void Render(const std::string& text, const char* idSeed, bool streaming = false);

// Syntax colouring of one line for a language tag (cpp, c, csharp, python, js, ts, rust, go, java,
// json, bash, powershell, cmake, sql...). Exposed for the developer-tools page.
void HighlightLine(const std::string& line, const std::string& lang, bool& inBlockComment);

} // namespace crisis::md
