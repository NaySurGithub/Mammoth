"""Generates the Dear ImGui bindings between php and the loader from one table.

Usage: python3 Mammoth.Tools/imgui/generate.py

Writes Mammoth.Loader/src/render/ImGuiCalls.cpp (the dispatch the loader runs), and in Mammoth.API/src/mammoth/imgui
the ImGui and DrawList classes plus one class per ImGui enum, read from imgui.h. Run it after changing FUNCTIONS or
updating ImGui, and commit what it writes.

A row is a C++ signature with php types:
    string string? int uint float bool vec2 vec4 key dir         by value; ? lets php pass null
    bool& bool&? int& float& float2& float3& float4& int2& int3& int4& text&    by reference, written back
    strings floats points                                        php arrays
A trailing "@ expression" replaces the call; {name} is the converted argument.
DrawList rows run on the draw list the php object stands for.
"""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
IMGUI_H = ROOT / "Mammoth.Loader/libraries/imgui/imgui.h"
CPP_OUT = ROOT / "Mammoth.Loader/src/render/ImGuiCalls.cpp"
PHP_DIR = ROOT / "Mammoth.API/src/mammoth/imgui"

FUNCTIONS = """
# windows
bool Begin(string name, bool&? open = null, int flags = 0)
void End()
bool BeginChild(string id, vec2 size = [0, 0], int child_flags = 0, int window_flags = 0)
void EndChild()
bool IsWindowAppearing()
bool IsWindowCollapsed()
bool IsWindowFocused(int flags = 0)
bool IsWindowHovered(int flags = 0)
vec2 GetWindowPos()
vec2 GetWindowSize()
float GetWindowWidth()
float GetWindowHeight()
void SetNextWindowPos(vec2 pos, int cond = 0, vec2 pivot = [0, 0])
void SetNextWindowSize(vec2 size, int cond = 0)
void SetNextWindowSizeConstraints(vec2 size_min, vec2 size_max)
void SetNextWindowContentSize(vec2 size)
void SetNextWindowCollapsed(bool collapsed, int cond = 0)
void SetNextWindowFocus()
void SetNextWindowScroll(vec2 scroll)
void SetNextWindowBgAlpha(float alpha)
void SetWindowPos(vec2 pos, int cond = 0)
void SetWindowSize(vec2 size, int cond = 0)
void SetWindowCollapsed(bool collapsed, int cond = 0)
void SetWindowFocus()
void SetWindowPosByName(string name, vec2 pos, int cond = 0) @ ImGui::SetWindowPos({name}, {pos}, {cond})
void SetWindowSizeByName(string name, vec2 size, int cond = 0) @ ImGui::SetWindowSize({name}, {size}, {cond})
void SetWindowCollapsedByName(string name, bool collapsed, int cond = 0) @ ImGui::SetWindowCollapsed({name}, {collapsed}, {cond})
void SetWindowFocusByName(string name) @ ImGui::SetWindowFocus({name})
float GetScrollX()
float GetScrollY()
void SetScrollX(float scroll_x)
void SetScrollY(float scroll_y)
float GetScrollMaxX()
float GetScrollMaxY()
void SetScrollHereX(float center_x_ratio = 0.5)
void SetScrollHereY(float center_y_ratio = 0.5)
void SetScrollFromPosX(float local_x, float center_x_ratio = 0.5)
void SetScrollFromPosY(float local_y, float center_y_ratio = 0.5)
# parameters stacks
void PushStyleColor(int idx, uint col)
void PushStyleColorVec4(int idx, vec4 col) @ ImGui::PushStyleColor({idx}, {col})
void PopStyleColor(int count = 1)
void PushStyleVar(int idx, float val)
void PushStyleVarVec2(int idx, vec2 val) @ ImGui::PushStyleVar({idx}, {val})
void PushStyleVarX(int idx, float val_x)
void PushStyleVarY(int idx, float val_y)
void PopStyleVar(int count = 1)
void PushItemFlag(int option, bool enabled)
void PopItemFlag()
void PushItemWidth(float item_width)
void PopItemWidth()
void SetNextItemWidth(float item_width)
float CalcItemWidth()
void PushTextWrapPos(float wrap_local_pos_x = 0.0)
void PopTextWrapPos()
void PushFontSize(float size) @ ImGui::PushFont(nullptr, {size})
void PopFont()
float GetFontSize()
uint GetColorU32(int idx, float alpha_mul = 1.0)
uint GetColorU32Vec4(vec4 col) @ ImGui::GetColorU32({col})
vec4 GetStyleColorVec4(int idx)
# layout
void Separator()
void SameLine(float offset_from_start_x = 0.0, float spacing = -1.0)
void NewLine()
void Spacing()
void Dummy(vec2 size)
void Indent(float indent_w = 0.0)
void Unindent(float indent_w = 0.0)
void BeginGroup()
void EndGroup()
vec2 GetCursorScreenPos()
void SetCursorScreenPos(vec2 pos)
vec2 GetContentRegionAvail()
vec2 GetCursorPos()
float GetCursorPosX()
float GetCursorPosY()
void SetCursorPos(vec2 local_pos)
void SetCursorPosX(float local_x)
void SetCursorPosY(float local_y)
vec2 GetCursorStartPos()
void AlignTextToFramePadding()
float GetTextLineHeight()
float GetTextLineHeightWithSpacing()
float GetFrameHeight()
float GetFrameHeightWithSpacing()
# id stack
void PushID(string id)
void PopID()
uint GetID(string id)
# text
void Text(string text) @ ImGui::TextUnformatted({text})
void TextColored(vec4 col, string text) @ ImGui::TextColored({col}, "%s", {text})
void TextDisabled(string text) @ ImGui::TextDisabled("%s", {text})
void TextWrapped(string text) @ ImGui::TextWrapped("%s", {text})
void LabelText(string label, string text) @ ImGui::LabelText({label}, "%s", {text})
void BulletText(string text) @ ImGui::BulletText("%s", {text})
void SeparatorText(string label)
# main widgets
bool Button(string label, vec2 size = [0, 0])
bool SmallButton(string label)
bool InvisibleButton(string id, vec2 size, int flags = 0)
bool ArrowButton(string id, dir dir)
bool Checkbox(string label, bool& value)
bool CheckboxFlags(string label, int& flags, int flags_value)
bool RadioButton(string label, bool active)
bool RadioButtonInt(string label, int& value, int button_value) @ ImGui::RadioButton({label}, {value}, {button_value})
void ProgressBar(float fraction, vec2 size = [-FLT_MIN, 0], string? overlay = null)
void Bullet()
bool TextLink(string label)
bool TextLinkOpenURL(string label, string? url = null)
# combo
bool BeginCombo(string label, string preview_value, int flags = 0)
void EndCombo()
bool Combo(string label, int& current_item, strings items, int popup_max_height_in_items = -1)
# drags
bool DragFloat(string label, float& value, float speed = 1.0, float min = 0.0, float max = 0.0, string format = "%.3f", int flags = 0)
bool DragFloat2(string label, float2& value, float speed = 1.0, float min = 0.0, float max = 0.0, string format = "%.3f", int flags = 0)
bool DragFloat3(string label, float3& value, float speed = 1.0, float min = 0.0, float max = 0.0, string format = "%.3f", int flags = 0)
bool DragFloat4(string label, float4& value, float speed = 1.0, float min = 0.0, float max = 0.0, string format = "%.3f", int flags = 0)
bool DragFloatRange2(string label, float& current_min, float& current_max, float speed = 1.0, float min = 0.0, float max = 0.0, string format = "%.3f", string? format_max = null, int flags = 0)
bool DragInt(string label, int& value, float speed = 1.0, int min = 0, int max = 0, string format = "%d", int flags = 0)
bool DragInt2(string label, int2& value, float speed = 1.0, int min = 0, int max = 0, string format = "%d", int flags = 0)
bool DragInt3(string label, int3& value, float speed = 1.0, int min = 0, int max = 0, string format = "%d", int flags = 0)
bool DragInt4(string label, int4& value, float speed = 1.0, int min = 0, int max = 0, string format = "%d", int flags = 0)
bool DragIntRange2(string label, int& current_min, int& current_max, float speed = 1.0, int min = 0, int max = 0, string format = "%d", string? format_max = null, int flags = 0)
# sliders
bool SliderFloat(string label, float& value, float min, float max, string format = "%.3f", int flags = 0)
bool SliderFloat2(string label, float2& value, float min, float max, string format = "%.3f", int flags = 0)
bool SliderFloat3(string label, float3& value, float min, float max, string format = "%.3f", int flags = 0)
bool SliderFloat4(string label, float4& value, float min, float max, string format = "%.3f", int flags = 0)
bool SliderAngle(string label, float& radians, float degrees_min = -360.0, float degrees_max = 360.0, string format = "%.0f deg", int flags = 0)
bool SliderInt(string label, int& value, int min, int max, string format = "%d", int flags = 0)
bool SliderInt2(string label, int2& value, int min, int max, string format = "%d", int flags = 0)
bool SliderInt3(string label, int3& value, int min, int max, string format = "%d", int flags = 0)
bool SliderInt4(string label, int4& value, int min, int max, string format = "%d", int flags = 0)
bool VSliderFloat(string label, vec2 size, float& value, float min, float max, string format = "%.3f", int flags = 0)
bool VSliderInt(string label, vec2 size, int& value, int min, int max, string format = "%d", int flags = 0)
# inputs
bool InputText(string label, text& text, int flags = 0)
bool InputTextMultiline(string label, text& text, vec2 size = [0, 0], int flags = 0)
bool InputTextWithHint(string label, string hint, text& text, int flags = 0)
bool InputFloat(string label, float& value, float step = 0.0, float step_fast = 0.0, string format = "%.3f", int flags = 0)
bool InputFloat2(string label, float2& value, string format = "%.3f", int flags = 0)
bool InputFloat3(string label, float3& value, string format = "%.3f", int flags = 0)
bool InputFloat4(string label, float4& value, string format = "%.3f", int flags = 0)
bool InputInt(string label, int& value, int step = 1, int step_fast = 100, int flags = 0)
bool InputInt2(string label, int2& value, int flags = 0)
bool InputInt3(string label, int3& value, int flags = 0)
bool InputInt4(string label, int4& value, int flags = 0)
# colors
bool ColorEdit3(string label, float3& color, int flags = 0)
bool ColorEdit4(string label, float4& color, int flags = 0)
bool ColorPicker3(string label, float3& color, int flags = 0)
bool ColorPicker4(string label, float4& color, int flags = 0)
bool ColorButton(string id, vec4 color, int flags = 0, vec2 size = [0, 0])
void SetColorEditOptions(int flags)
# trees
bool TreeNode(string label)
bool TreeNodeEx(string label, int flags = 0)
void TreePush(string id)
void TreePop()
float GetTreeNodeToLabelSpacing()
bool CollapsingHeader(string label, int flags = 0)
bool CollapsingHeaderClosable(string label, bool&? visible, int flags = 0) @ ImGui::CollapsingHeader({label}, {visible}, {flags})
void SetNextItemOpen(bool open, int cond = 0)
void SetNextItemStorageID(uint id)
# selectables and lists
bool Selectable(string label, bool selected = false, int flags = 0, vec2 size = [0, 0])
bool SelectableToggle(string label, bool& selected, int flags = 0, vec2 size = [0, 0]) @ ImGui::Selectable({label}, {selected}, {flags}, {size})
bool BeginListBox(string label, vec2 size = [0, 0])
void EndListBox()
bool ListBox(string label, int& current_item, strings items, int height_in_items = -1)
# plots
void PlotLines(string label, floats values, int values_offset = 0, string? overlay_text = null, float scale_min = FLT_MAX, float scale_max = FLT_MAX, vec2 graph_size = [0, 0])
void PlotHistogram(string label, floats values, int values_offset = 0, string? overlay_text = null, float scale_min = FLT_MAX, float scale_max = FLT_MAX, vec2 graph_size = [0, 0])
# menus
bool BeginMenuBar()
void EndMenuBar()
bool BeginMainMenuBar()
void EndMainMenuBar()
bool BeginMenu(string label, bool enabled = true)
void EndMenu()
bool MenuItem(string label, string? shortcut = null, bool selected = false, bool enabled = true)
bool MenuItemToggle(string label, string? shortcut, bool& selected, bool enabled = true) @ ImGui::MenuItem({label}, {shortcut}, {selected}, {enabled})
# tooltips
bool BeginTooltip()
void EndTooltip()
void SetTooltip(string text) @ ImGui::SetTooltip("%s", {text})
bool BeginItemTooltip()
void SetItemTooltip(string text) @ ImGui::SetItemTooltip("%s", {text})
# popups
bool BeginPopup(string id, int flags = 0)
bool BeginPopupModal(string name, bool&? open = null, int flags = 0)
void EndPopup()
void OpenPopup(string id, int popup_flags = 0)
void OpenPopupOnItemClick(string? id = null, int popup_flags = 1)
void CloseCurrentPopup()
bool BeginPopupContextItem(string? id = null, int popup_flags = 1)
bool BeginPopupContextWindow(string? id = null, int popup_flags = 1)
bool BeginPopupContextVoid(string? id = null, int popup_flags = 1)
bool IsPopupOpen(string id, int flags = 0)
# tables
bool BeginTable(string id, int columns, int flags = 0, vec2 outer_size = [0, 0], float inner_width = 0.0)
void EndTable()
void TableNextRow(int row_flags = 0, float min_row_height = 0.0)
bool TableNextColumn()
bool TableSetColumnIndex(int column)
void TableSetupColumn(string label, int flags = 0, float init_width_or_weight = 0.0, uint user_id = 0)
void TableSetupScrollFreeze(int columns, int rows)
void TableHeader(string label)
void TableHeadersRow()
void TableAngledHeadersRow()
int TableGetColumnCount()
int TableGetColumnIndex()
int TableGetRowIndex()
string TableGetColumnName(int column = -1)
int TableGetColumnFlags(int column = -1)
void TableSetColumnEnabled(int column, bool enabled)
int TableGetHoveredColumn()
void TableSetBgColor(int target, uint color, int column = -1)
void Columns(int count = 1, string? id = null, bool borders = true)
void NextColumn()
int GetColumnIndex()
float GetColumnWidth(int column = -1)
void SetColumnWidth(int column, float width)
float GetColumnOffset(int column = -1)
void SetColumnOffset(int column, float offset)
int GetColumnsCount()
# tabs
bool BeginTabBar(string id, int flags = 0)
void EndTabBar()
bool BeginTabItem(string label, bool&? open = null, int flags = 0)
void EndTabItem()
bool TabItemButton(string label, int flags = 0)
void SetTabItemClosed(string label)
# disabling and clipping
void BeginDisabled(bool disabled = true)
void EndDisabled()
void PushClipRect(vec2 min, vec2 max, bool intersect_with_current_clip_rect)
void PopClipRect()
# focus and item state
void SetItemDefaultFocus()
void SetKeyboardFocusHere(int offset = 0)
void SetNextItemAllowOverlap()
bool IsItemHovered(int flags = 0)
bool IsItemActive()
bool IsItemFocused()
bool IsItemClicked(int mouse_button = 0)
bool IsItemVisible()
bool IsItemEdited()
bool IsItemActivated()
bool IsItemDeactivated()
bool IsItemDeactivatedAfterEdit()
bool IsItemToggledOpen()
bool IsAnyItemHovered()
bool IsAnyItemActive()
bool IsAnyItemFocused()
uint GetItemID()
vec2 GetItemRectMin()
vec2 GetItemRectMax()
vec2 GetItemRectSize()
# viewport and misc
vec2 GetMainViewportSize() @ ImGui::GetMainViewport()->Size
vec2 GetMainViewportPos() @ ImGui::GetMainViewport()->Pos
vec2 GetMainViewportWorkSize() @ ImGui::GetMainViewport()->WorkSize
vec2 GetMainViewportWorkPos() @ ImGui::GetMainViewport()->WorkPos
bool IsRectVisible(vec2 size)
bool IsRectVisibleBetween(vec2 min, vec2 max) @ ImGui::IsRectVisible({min}, {max})
float GetTime()
int GetFrameCount()
string GetStyleColorName(int idx)
vec2 CalcTextSize(string text, bool hide_text_after_double_hash = false, float wrap_width = -1.0) @ ImGui::CalcTextSize({text}, nullptr, {hide_text_after_double_hash}, {wrap_width})
uint ColorConvertFloat4ToU32(vec4 color)
vec4 ColorConvertU32ToFloat4(uint color)
float GetFramerate() @ ImGui::GetIO().Framerate
vec2 GetDisplaySize() @ ImGui::GetIO().DisplaySize
bool WantCaptureMouse() @ ImGui::GetIO().WantCaptureMouse
bool WantCaptureKeyboard() @ ImGui::GetIO().WantCaptureKeyboard
void SetFontGlobalScale(float scale) @ (ImGui::GetStyle().FontScaleMain = {scale})
void StyleColorsDark()
void StyleColorsLight()
void StyleColorsClassic()
void ShowMetricsWindow(bool&? open = null)
void ShowDebugLogWindow(bool&? open = null)
void ShowIDStackToolWindow(bool&? open = null)
string GetVersion()
# keyboard and mouse
bool IsKeyDown(key key)
bool IsKeyPressed(key key, bool repeat = true)
bool IsKeyReleased(key key)
bool IsKeyChordPressed(int key_chord)
int GetKeyPressedAmount(key key, float repeat_delay, float rate)
string GetKeyName(key key)
void SetNextFrameWantCaptureKeyboard(bool want_capture_keyboard)
bool Shortcut(int key_chord, int flags = 0)
void SetNextItemShortcut(int key_chord, int flags = 0)
bool IsMouseDown(int button)
bool IsMouseClicked(int button, bool repeat = false)
bool IsMouseReleased(int button)
bool IsMouseDoubleClicked(int button)
int GetMouseClickedCount(int button)
bool IsMouseHoveringRect(vec2 min, vec2 max, bool clip = true)
bool IsAnyMouseDown()
vec2 GetMousePos()
vec2 GetMousePosOnOpeningCurrentPopup()
bool IsMouseDragging(int button, float lock_threshold = -1.0)
vec2 GetMouseDragDelta(int button = 0, float lock_threshold = -1.0)
void ResetMouseDragDelta(int button = 0)
int GetMouseCursor()
void SetMouseCursor(int cursor_type)
void SetNextFrameWantCaptureMouse(bool want_capture_mouse)
string GetClipboardText() @ (ImGui::GetClipboardText() != nullptr ? ImGui::GetClipboardText() : "")
void SetClipboardText(string text)
# draw lists, on the window, in front of everything or behind every window
DrawList.void PushClipRect(vec2 min, vec2 max, bool intersect_with_current_clip_rect = false)
DrawList.void PushClipRectFullScreen()
DrawList.void PopClipRect()
DrawList.void AddLine(vec2 p1, vec2 p2, uint col, float thickness = 1.0)
DrawList.void AddRect(vec2 min, vec2 max, uint col, float rounding = 0.0, int flags = 0, float thickness = 1.0)
DrawList.void AddRectFilled(vec2 min, vec2 max, uint col, float rounding = 0.0, int flags = 0)
DrawList.void AddRectFilledMultiColor(vec2 min, vec2 max, uint col_upper_left, uint col_upper_right, uint col_bottom_right, uint col_bottom_left)
DrawList.void AddQuad(vec2 p1, vec2 p2, vec2 p3, vec2 p4, uint col, float thickness = 1.0)
DrawList.void AddQuadFilled(vec2 p1, vec2 p2, vec2 p3, vec2 p4, uint col)
DrawList.void AddTriangle(vec2 p1, vec2 p2, vec2 p3, uint col, float thickness = 1.0)
DrawList.void AddTriangleFilled(vec2 p1, vec2 p2, vec2 p3, uint col)
DrawList.void AddCircle(vec2 center, float radius, uint col, int segments = 0, float thickness = 1.0)
DrawList.void AddCircleFilled(vec2 center, float radius, uint col, int segments = 0)
DrawList.void AddNgon(vec2 center, float radius, uint col, int segments, float thickness = 1.0)
DrawList.void AddNgonFilled(vec2 center, float radius, uint col, int segments)
DrawList.void AddEllipse(vec2 center, vec2 radius, uint col, float rotation = 0.0, int segments = 0, float thickness = 1.0)
DrawList.void AddEllipseFilled(vec2 center, vec2 radius, uint col, float rotation = 0.0, int segments = 0)
DrawList.void AddText(vec2 pos, uint col, string text) @ {list}->AddText({pos}, {col}, {text})
DrawList.void AddTextSized(float size, vec2 pos, uint col, string text, float wrap_width = 0.0) @ {list}->AddText(nullptr, {size}, {pos}, {col}, {text}, nullptr, {wrap_width})
DrawList.void AddBezierCubic(vec2 p1, vec2 p2, vec2 p3, vec2 p4, uint col, float thickness, int segments = 0)
DrawList.void AddBezierQuadratic(vec2 p1, vec2 p2, vec2 p3, uint col, float thickness, int segments = 0)
DrawList.void AddPolyline(points points, uint col, int flags, float thickness)
DrawList.void AddConvexPolyFilled(points points, uint col)
DrawList.void AddConcavePolyFilled(points points, uint col)
DrawList.void AddShadowRect(vec2 min, vec2 max, uint shadow_col, float shadow_thickness, vec2 shadow_offset, int flags = 0, float rounding = 0.0)
DrawList.void AddShadowCircle(vec2 center, float radius, uint shadow_col, float shadow_thickness, vec2 shadow_offset, int flags = 0, int segments = 12)
"""

# enums turned into php classes: imgui.h name -> php class, member prefixes to strip
ENUMS = {
    "ImGuiWindowFlags_": "WindowFlags", "ImGuiChildFlags_": "ChildFlags", "ImGuiItemFlags_": "ItemFlags",
    "ImGuiInputTextFlags_": "InputTextFlags", "ImGuiTreeNodeFlags_": "TreeNodeFlags", "ImGuiPopupFlags_": "PopupFlags",
    "ImGuiSelectableFlags_": "SelectableFlags", "ImGuiComboFlags_": "ComboFlags", "ImGuiTabBarFlags_": "TabBarFlags",
    "ImGuiTabItemFlags_": "TabItemFlags", "ImGuiFocusedFlags_": "FocusedFlags", "ImGuiHoveredFlags_": "HoveredFlags",
    "ImGuiDir": "Dir", "ImGuiKey": "Key", "ImGuiInputFlags_": "InputFlags", "ImGuiCol_": "Col",
    "ImGuiStyleVar_": "StyleVar", "ImGuiButtonFlags_": "ButtonFlags", "ImGuiColorEditFlags_": "ColorEditFlags",
    "ImGuiSliderFlags_": "SliderFlags", "ImGuiMouseButton_": "MouseButton", "ImGuiMouseCursor_": "MouseCursor",
    "ImGuiCond_": "Cond", "ImGuiTableFlags_": "TableFlags", "ImGuiTableColumnFlags_": "TableColumnFlags",
    "ImGuiTableRowFlags_": "TableRowFlags", "ImGuiTableBgTarget_": "TableBgTarget", "ImDrawFlags_": "DrawFlags",
}

# how many values each type takes in the flat argument list
WIDTH = {"vec2": 2, "vec4": 4, "float2&": 2, "float3&": 3, "float4&": 4, "int2&": 2, "int3&": 3, "int4&": 4}
REFS = {"bool&", "bool&?", "int&", "float&", "float2&", "float3&", "float4&", "int2&", "int3&", "int4&", "text&"}
PHP_TYPE = {
    "string": "string", "string?": "?string", "int": "int", "uint": "int", "float": "float", "bool": "bool",
    "vec2": "array", "vec4": "array", "key": "int", "dir": "int", "bool&": "bool", "bool&?": "?bool", "int&": "int",
    "float&": "float", "float2&": "array", "float3&": "array", "float4&": "array", "int2&": "array",
    "int3&": "array", "int4&": "array", "text&": "string", "strings": "array", "floats": "array", "points": "array",
}
PHP_RETURN = {"void": "void", "bool": "bool", "int": "int", "uint": "int", "float": "float", "vec2": "array",
              "vec4": "array", "string": "string"}
RETURN_WIDTH = {"void": 0, "vec2": 2, "vec4": 4}


def parse(line):
    match = re.match(r"(?:(DrawList)\.)?(\w+) (\w+)\((.*?)\)(?:\s*@\s*(.+))?$", line)
    if not match:
        raise SystemExit(f"can't read: {line}")
    owner, result, name, params, expression = match.groups()
    parameters = []
    for part in filter(None, (p.strip() for p in split_params(params))):
        declaration, _, default = part.partition("=")
        kind, _, parameter = declaration.strip().rpartition(" ")
        parameters.append((kind, parameter, default.strip() or None))
    return {"owner": owner or "ImGui", "result": result, "name": name, "params": parameters, "expression": expression}


def split_params(text):
    depth, current, parts = 0, "", []
    for character in text:
        depth += character == "["
        depth -= character == "]"
        if character == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += character
    return parts + [current]


def cpp_case(index, function):
    lines = [f"    case {index}: {{ // {function['owner']}::{function['name']}"]
    if function["owner"] == "DrawList":
        lines.append("        ImDrawList* list = draw_list(in.integer());")
    names = {}
    writes = []
    for kind, name, _ in function["params"]:
        variable = f"a_{name}"
        if kind == "string":
            lines.append(f"        const char* {variable} = in.string();")
            names[name] = variable
        elif kind == "string?":
            lines.append(f"        const char* {variable} = in.nullable_string();")
            names[name] = variable
        elif kind in ("int", "key", "dir"):
            cast = {"int": "static_cast<int>", "key": "static_cast<ImGuiKey>", "dir": "static_cast<ImGuiDir>"}[kind]
            lines.append(f"        const auto {variable} = {cast}(in.integer());")
            names[name] = variable
        elif kind == "uint":
            lines.append(f"        const auto {variable} = static_cast<ImU32>(in.integer());")
            names[name] = variable
        elif kind == "float":
            lines.append(f"        const float {variable} = in.number();")
            names[name] = variable
        elif kind == "bool":
            lines.append(f"        const bool {variable} = in.boolean();")
            names[name] = variable
        elif kind == "vec2":
            lines.append(f"        const ImVec2 {variable} = in.vec2();")
            names[name] = variable
        elif kind == "vec4":
            lines.append(f"        const ImVec4 {variable} = in.vec4();")
            names[name] = variable
        elif kind == "bool&":
            lines.append(f"        bool {variable} = in.boolean();")
            names[name] = f"&{variable}"
            writes.append(f"out.boolean({variable});")
        elif kind == "bool&?":
            lines.append(f"        bool {variable}_value = false;")
            lines.append(f"        bool* {variable} = in.nullable_boolean({variable}_value);")
            names[name] = variable
            writes.append(f"out.nullable_boolean({variable});")
        elif kind in ("int&", "float&"):
            reader = "integer" if kind == "int&" else "number"
            cpp = "int" if kind == "int&" else "float"
            lines.append(f"        {cpp} {variable} = static_cast<{cpp}>(in.{reader}());")
            names[name] = f"&{variable}"
            writes.append(f"out.{'integer' if kind == 'int&' else 'number'}({variable});")
        elif kind in ("float2&", "float3&", "float4&", "int2&", "int3&", "int4&"):
            count = WIDTH[kind]
            cpp = "float" if kind.startswith("float") else "int"
            reader = "number" if cpp == "float" else "integer"
            values = ", ".join(f"static_cast<{cpp}>(in.{reader}())" for _ in range(count))
            lines.append(f"        {cpp} {variable}[{count}] = {{{values}}};")
            names[name] = variable
            writer = "number" if cpp == "float" else "integer"
            writes.append(f"for (const {cpp} value : {variable}) {{ out.{writer}(value); }}")
        elif kind == "text&":
            lines.append(f"        std::vector<char> {variable} = in.text_buffer();")
            names[name] = f"{variable}.data(), {variable}.size()"
            writes.append(f"out.string({variable}.data());")
        elif kind == "strings":
            lines.append(f"        const std::vector<const char*> {variable} = in.strings();")
            names[name] = f"{variable}.data(), static_cast<int>({variable}.size())"
        elif kind == "floats":
            lines.append(f"        const std::vector<float> {variable} = in.floats();")
            names[name] = f"{variable}.data(), static_cast<int>({variable}.size())"
        elif kind == "points":
            lines.append(f"        const std::vector<ImVec2> {variable} = in.points();")
            names[name] = f"{variable}.data(), static_cast<int>({variable}.size())"
        else:
            raise SystemExit(f"{function['name']}: unknown type {kind}")
    if function["expression"]:
        call = function["expression"].format(list="list", **names)
    else:
        target = "list->" if function["owner"] == "DrawList" else "ImGui::"
        call = f"{target}{function['name']}({', '.join(names[name] for _, name, _ in function['params'])})"
    result = function["result"]
    if result == "void":
        lines.append(f"        {call};")
    else:
        writer = {"bool": "boolean", "int": "integer", "uint": "integer", "float": "number", "vec2": "vec2",
                  "vec4": "vec4", "string": "string"}[result]
        lines.append(f"        out.{writer}({call});")
    lines += [f"        {write}" for write in writes]
    lines += ["        return true;", "    }"]
    return lines


def php_default(kind, default):
    if default is None:
        return ""
    if default == "null":
        return " = null"
    if default.startswith("["):
        values = [value.strip() for value in default.strip("[]").split(",")]
        return " = [" + ", ".join(php_number(value) for value in values) + "]"
    if kind in ("float",):
        return f" = {php_number(default)}"
    return f" = {default}"


def php_number(value):
    return {"FLT_MAX": "PHP_FLOAT_MAX", "-FLT_MIN": "-PHP_FLOAT_MIN"}.get(value, value)


def php_method(index, function):
    owner = function["owner"]
    parameters = []
    arguments = ["$this->target"] if owner == "DrawList" else []
    for kind, name, default in function["params"]:
        variable = "$" + camel(name)
        reference = "&" if kind in REFS else ""
        parameters.append(f"{PHP_TYPE[kind]} {reference}{variable}{php_default(kind, default)}")
        if kind in ("vec2", "float2&", "int2&"):
            arguments += [f"{variable}[0]", f"{variable}[1]"]
        elif kind in ("float3&", "int3&"):
            arguments += [f"{variable}[{i}]" for i in range(3)]
        elif kind in ("vec4", "float4&", "int4&"):
            arguments += [f"{variable}[{i}]" for i in range(4)]
        elif kind in ("strings", "floats"):
            arguments += [f"count({variable})", f"...array_values({variable})"]
        elif kind == "points":
            arguments += [f"count({variable})", f"...self::flatten({variable})"]
        else:
            arguments.append(variable)
    result = function["result"]
    static = "static " if owner == "ImGui" else ""
    signature = f"    public {static}function {function['name']}({', '.join(parameters)}): {PHP_RETURN[result]} {{"
    call = f"native\\imgui({index}, [{', '.join(arguments)}])"
    body = []
    writes = [(kind, "$" + camel(name)) for kind, name, _ in function["params"] if kind in REFS]
    if result == "void" and not writes:
        body.append(f"        {call};")
    else:
        body.append(f"        $r = {call};")
        cursor = RETURN_WIDTH.get(result, 1)
        for kind, variable in writes:
            width = WIDTH.get(kind, 1)
            if kind == "bool&?":
                body.append(f"        if ({variable} !== null) {{")
                body.append(f"            {variable} = $r[{cursor}];")
                body.append("        }")
            elif width == 1:
                body.append(f"        {variable} = $r[{cursor}];")
            else:
                body.append(f"        {variable} = [" + ", ".join(f"$r[{cursor + i}]" for i in range(width)) + "];")
            cursor += width
        if result in ("vec2", "vec4"):
            body.append("        return [" + ", ".join(f"$r[{i}]" for i in range(RETURN_WIDTH[result])) + "];")
        elif result != "void":
            body.append("        return $r[0];")
    return [signature, *body, "    }"]


def camel(name):
    head, *rest = name.split("_")
    return head + "".join(part.capitalize() for part in rest)


def enums():
    header = IMGUI_H.read_text(encoding="utf-8")
    classes = {}
    for cpp_name, php_name in ENUMS.items():
        match = re.search(r"^enum " + re.escape(cpp_name) + r"\b[^{;]*\{(.*?)^\};", header, re.S | re.M)
        if not match:
            raise SystemExit(f"enum {cpp_name} is not in imgui.h")
        values = {}
        for line in match.group(1).splitlines():
            line = line.split("//")[0].strip().rstrip(",")
            entry = re.match(r"(Im\w+?)(?:\s*=\s*(.+))?$", line)
            if not entry or line.startswith("#"):
                continue
            member, expression = entry.groups()
            if expression is None:
                value = (max(values.values()) + 1) if values else 0
            else:
                expression = re.sub(r"\b(\d+)u\b", r"\1", expression)
                expression = re.sub(r"\(int\)|\(ImU32\)|\(unsigned int\)", "", expression)
                try:
                    value = eval(expression, {}, values)
                except Exception:
                    continue
            values[member] = value
        members = {}
        for member, value in values.items():
            short = re.sub(r"^(ImGui|Im)(\w+?)_", "", member)
            if member.startswith("ImGuiMod_"):
                short = "Mod" + member[len("ImGuiMod_"):]
            if member.endswith(("_COUNT", "_BEGIN", "_END")) or "COUNT" in short or short.startswith("NamedKey"):
                continue
            if short[0].isdigit():
                short = "Num" + short
            members[short] = value
        classes[php_name] = members
    return classes


def main():
    functions = [parse(line.strip()) for line in FUNCTIONS.splitlines() if line.strip() and not line.startswith("#")]

    cpp = [
        "// generated by Mammoth.Tools/imgui/generate.py from its FUNCTIONS table, edit the table instead",
        "",
        '#include "render/ImGuiBridge.hpp"',
        "",
        "#include <imgui.h>",
        "",
        "#include <vector>",
        "",
        "namespace mammoth::render::imgui_bridge {",
        "",
        "bool call(int op, Reader& in, Writer& out) {",
        "    switch (op) {",
    ]
    for index, function in enumerate(functions):
        cpp += cpp_case(index, function)
    cpp += ["    default:", "        return false;", "    }", "}", "", "}", ""]
    CPP_OUT.write_text("\n".join(cpp), encoding="utf-8")

    PHP_DIR.mkdir(parents=True, exist_ok=True)
    header = ["<?php", "", "// generated by Mammoth.Tools/imgui/generate.py, edit the table there instead", "",
              "declare(strict_types=1);", "", "namespace mammoth\\imgui;", ""]
    imgui = header + ["use mammoth\\native;", "",
                      "/**",
                      " * Dear ImGui, inside a RenderEvent only; same names and arguments as the C++ api,",
                      " * vectors and colors are arrays like [x, y] and [r, g, b, a], references are written back",
                      " */",
                      "final class ImGui {", "",
                      "    private function __construct() {", "    }", "",
                      "    /**", "     * a color for draw lists and PushStyleColor, 0 to 255 each", "     */",
                      "    public static function Col32(int $r, int $g, int $b, int $a = 255): int {",
                      "        return ($a << 24) | ($b << 16) | ($g << 8) | $r;", "    }", "",
                      "    /**", "     * drawn over the current window", "     */",
                      "    public static function GetWindowDrawList(): DrawList {",
                      "        return new DrawList(DrawList::WINDOW);", "    }", "",
                      "    /**", "     * drawn over every window, for hud style overlays", "     */",
                      "    public static function GetForegroundDrawList(): DrawList {",
                      "        return new DrawList(DrawList::FOREGROUND);", "    }", "",
                      "    /**", "     * drawn behind every window", "     */",
                      "    public static function GetBackgroundDrawList(): DrawList {",
                      "        return new DrawList(DrawList::BACKGROUND);", "    }", ""]
    draw_list = header + ["use mammoth\\native;", "",
                          "final class DrawList {", "",
                          "    public const WINDOW = 0;", "    public const FOREGROUND = 1;",
                          "    public const BACKGROUND = 2;", "",
                          "    public function __construct(private readonly int $target) {", "    }", "",
                          "    /**", "     * @param list<array{float, float}> $points", "     * @return list<float>",
                          "     */",
                          "    private static function flatten(array $points): array {",
                          "        return array_merge(...array_map(static fn(array $p): array => [$p[0], $p[1]], "
                          "array_values($points)));",
                          "    }", ""]
    for index, function in enumerate(functions):
        target = draw_list if function["owner"] == "DrawList" else imgui
        target += php_method(index, function) + [""]
    imgui[-1:] = ["}", ""]
    draw_list[-1:] = ["}", ""]
    (PHP_DIR / "ImGui.php").write_text("\n".join(imgui), encoding="utf-8")
    (PHP_DIR / "DrawList.php").write_text("\n".join(draw_list), encoding="utf-8")

    for php_name, members in enums().items():
        lines = header + [f"final class {php_name} {{", ""]
        lines += [f"    public const {member} = {value};" for member, value in members.items()]
        lines += ["", "    private function __construct() {", "    }", "}", ""]
        (PHP_DIR / f"{php_name}.php").write_text("\n".join(lines), encoding="utf-8")
    print(f"{len(functions)} functions, {len(ENUMS)} enums")


if __name__ == "__main__":
    main()
