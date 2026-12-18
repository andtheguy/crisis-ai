// Crisis AI - custom widgets drawn with ImDrawList for a non-default look.
#pragma once
#include "imgui.h"
#include <cstddef>

namespace crisis::widgets {

// Smoothly animated 0..1 value keyed by ImGuiID (hover/selection transitions).
float Animate(ImGuiID id, bool target, float speed = 12.f);

bool SidebarItem(const char* icon, const char* label, bool selected, const char* idSuffix = nullptr);
bool AccentButton(const char* icon, const char* label, ImVec2 size);
bool GhostButton(const char* icon, const char* label, ImVec2 size = ImVec2(0, 0));
bool IconButton(const char* icon, const char* tooltip, float size = 30.f, bool enabled = true);
void SectionLabel(const char* text);
void EmptyHint(const char* text);
void TopBar(const char* title, const char* status, unsigned statusColor = 0);
void CenteredText(float cx, float y, const char* text, unsigned color);
void StatusDot(unsigned color);

// Bottom message composer. Returns true when the user submits (Enter or Send button).
// Sets *stopClicked when the stop button is pressed during generation.
bool Composer(char* buf, size_t bufSize, bool enabled, bool generating, bool* stopClicked = nullptr,
              const char* placeholder = "Message Crisis AI...");

} // namespace crisis::widgets
