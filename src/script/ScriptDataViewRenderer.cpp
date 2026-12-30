#include <script/ScriptDataViewRenderer.h>
#include <script/ScriptDataViewModel.h>
#include <script/ScriptEntryEditors.h>
#include <script/ScriptEntryLink.h>
#include <functional>
#include <wx/dc.h>
#include <wx/renderer.h>
#include <wx/settings.h>
#include <wx/time.h>
#include <landstalker/main/GameData.h>
#include <misc/DataViewEditorKeys.h>

static wxRect TextBand(wxRect rect, int height)
{
	if (height < rect.height)
	{
		rect.y += (rect.height - height) / 2;
		rect.height = height;
	}
	return rect;
}

using namespace ScriptRow;

ScriptDataViewRenderer::ScriptDataViewRenderer(wxDataViewCellMode mode, std::shared_ptr<Landstalker::GameData> gd, int editor_height)
	: wxDataViewCustomRenderer("long", mode, wxALIGN_LEFT),
	  m_editor_height(editor_height),
	  m_index(-1),
	  m_gd(gd)
{
}

bool ScriptDataViewRenderer::Render(wxRect rect, wxDC* dc, int state)
{
	m_value = Entry(m_index);
	if (m_value && GetOwner())
	{
		if (GetOwner()->GetModelColumn() == 0)
		{
			RenderText(wxString::Format("%ld", m_index), 0, TextBand(rect, GetTextExtent("Xy").y), dc, state);
		}
		else
		{
			m_cell_rect = rect;
			m_link_rects.erase(m_index);
			RenderLabel(rect, dc, state);
		}
		if (m_value->GetEnd())
		{
			ScriptRow::DrawSeparator(*dc, rect);
		}
		m_value = nullptr;
	}
	return true;
}

void ScriptDataViewRenderer::RenderLabel(wxRect rect, wxDC* dc, int state)
{
	// Keep the text and bubble inside the cell, clear of the End divider.
	rect.Deflate(0, 3);
	const auto& style = GetBubbleStyle(m_value->GetType());
	const auto font = dc->GetFont().Bold();
	InsertRenderBubble(rect, dc, state, style.text, style.bg, LABEL_WIDTH, &font, &style.fg);
	if (rect.width <= 0) return;
	switch (m_value->GetType())
	{
	case Landstalker::ScriptTableEntryType::STRING:
		return RenderStringProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::ITEM_LOAD:
		return RenderSetItemProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::NUMBER_LOAD:
		return RenderSetNumberProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::GIVE_ITEM:
	case Landstalker::ScriptTableEntryType::GIVE_MONEY:
		return;
	case Landstalker::ScriptTableEntryType::SET_FLAG:
		return RenderSetFlagProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::PLAY_BGM:
		return RenderPlayBGMProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::PLAY_CUTSCENE:
		return RenderCutsceneProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::SET_SPEAKER:
		return RenderSetSpeakerProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::SET_GLOBAL_SPEAKER:
		return RenderSetGlobalSpeakerProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::GLOBAL_CHAR_LOAD:
		return RenderLoadGlobalSpeakerProperties(rect, dc, state);
	case Landstalker::ScriptTableEntryType::INVALID:
	default:
		return RenderInvalidProperties(rect, dc, state);
	}
}

void ScriptDataViewRenderer::InsertRenderLabel(wxRect& rect, wxDC* dc, int state, const wxString& text, int min_width, const wxFont* font, const wxColour* text_colour)
{
	if (rect.width <= 0 || text.empty()) return;
	wxFont orig_font;
	if (font)
	{
		orig_font = dc->GetFont();
		dc->SetFont(*font);
	}
	auto extent = dc->GetTextExtent(text);
	// See InsertRenderBubble()'s comment: RenderText() on GTK ignores `dc`, so forcing a colour
	// needs the attribute override, not just dc->SetTextForeground().
	const wxDataViewItemAttr orig_attr = GetAttr();
	wxColour orig_dc_colour;
	if (text_colour)
	{
		wxDataViewItemAttr attr = orig_attr;
		attr.SetColour(*text_colour);
		SetAttr(attr);
		orig_dc_colour = dc->GetTextForeground();
		dc->SetTextForeground(*text_colour);
	}
	RenderText(text, 2, TextBand(rect, extent.y), dc, state);
	if (text_colour)
	{
		SetAttr(orig_attr);
		dc->SetTextForeground(orig_dc_colour);
	}

	int new_width = std::max(extent.GetWidth() + 2, min_width);
	rect.x += new_width;
	rect.width -= new_width;
	if (font)
	{
		dc->SetFont(orig_font);
	}
}

void ScriptDataViewRenderer::InsertRenderBubble(wxRect& rect, wxDC* dc, int state, const wxString& text, const wxColour& colour, int min_width, const wxFont* font, const wxColour* text_colour)
{
	wxFont orig_font = dc->GetFont();
	if (font)
	{
		dc->SetFont(*font);
	}
	auto extent = dc->GetTextExtent(text);
	wxRect draw_rect = rect;

	draw_rect.width = extent.GetWidth() + 4;
	draw_rect.x += 2;

	// On GTK, a selected row's text is always painted in the theme's own selected-text colour -
	// any foreground colour/attribute we request is silently ignored while selected (this is
	// intentional upstream, so apps can't make selected text illegible). Our bubble background is
	// NOT ignored though, so forcing e.g. dark text against a light bubble would leave GTK's
	// (typically light) selected-text colour on top of it - illegible. Skip painting the bubble
	// fill while selected instead, so the native selection highlight shows through underneath;
	// that combination is guaranteed legible since it's what GTK itself renders selected text against.
	const bool selected = (state & wxDATAVIEW_CELL_SELECTED) != 0;
	if (!selected)
	{
		wxDCBrushChanger brush(*dc, wxBrush(colour));
		dc->DrawRoundedRectangle(draw_rect, 3);
	}

	// On GTK, RenderText() renders through a native GtkCellRendererText driven by GetAttr()
	// (see wx's src/gtk/dataview.cpp), completely ignoring `dc` - a dc->SetTextForeground() call
	// around this has no effect there. Push a temporary attribute override instead, which is what
	// actually reaches the renderer on that backend; other backends' RenderText() does read `dc`,
	// so set that too for them.
	const wxDataViewItemAttr orig_attr = GetAttr();
	wxColour orig_dc_colour;
	if (text_colour && !selected)
	{
		wxDataViewItemAttr attr = orig_attr;
		attr.SetColour(*text_colour);
		SetAttr(attr);
		orig_dc_colour = dc->GetTextForeground();
		dc->SetTextForeground(*text_colour);
	}
	RenderText(text, 2, TextBand(draw_rect, extent.y), dc, state);
	if (text_colour && !selected)
	{
		SetAttr(orig_attr);
		dc->SetTextForeground(orig_dc_colour);
	}

	int new_width = std::max(draw_rect.GetWidth() + 2, min_width);
	rect.x += new_width;
	rect.width -= new_width;
	if (font)
	{
		dc->SetFont(orig_font);
	}
}

void ScriptDataViewRenderer::InsertRenderCheckbox(wxRect& rect, wxDC* dc, int state, const wxString& text, bool checkstate, int min_width, const wxFont* font)
{
	wxFont orig_font = dc->GetFont();
	if (font)
	{
		dc->SetFont(*font);
	}
	else
	{
		dc->SetFont(dc->GetFont().Bold());
	}
	// Checkbox first, then label - matches the editor's own checkboxes (see ScriptEntryEditors.cpp's
	// ScriptStringEntryEditorCtrl), which are plain wxCheckBox without wxALIGN_RIGHT (GTK's default,
	// indicator-before-label layout - see that file's comment on why wxALIGN_RIGHT isn't used there).
	const wxRect start_rect = rect;
	wxWindow* const win = GetOwner()->GetOwner();
	wxRendererNative& renderer = wxRendererNative::Get();
	wxRect check_rect(wxRendererNative::Get().GetCheckBoxSize(GetView()));
	// Native GTK checkboxes inset the indicator inside the control bounds.
#ifdef __WXGTK__
	const int inset = win->FromDIP(4);
#else
	const int inset = 0;
#endif
	check_rect.x = rect.x + 2 + inset;
	check_rect.y = rect.y + (check_rect.height < rect.height ? (rect.height - check_rect.height) / 2 : 0);
	renderer.DrawCheckBox(win, *dc, check_rect, checkstate ? wxCONTROL_CHECKED : wxCONTROL_NONE);
	rect.x += check_rect.GetWidth() + 4 + inset;
	rect.width -= check_rect.GetWidth() + 4 + inset;
	InsertRenderLabel(rect, dc, state, text, 2);
	int new_width = std::max(rect.x - start_rect.x, min_width);
	rect.x = start_rect.x + new_width;
	rect.width = start_rect.width - new_width;
	dc->SetFont(orig_font);
}

void ScriptDataViewRenderer::InsertRenderName(wxRect& rect, wxDC* dc, int state, const wxString& name, int min_width)
{
	wxFont font = dc->GetFont().Italic();
	font.SetFamily(wxFONTFAMILY_TELETYPE);

	std::optional<ScriptEntryLink::Target> target;
	if (m_value)
	{
		target = ScriptEntryLink::Resolve(m_gd, *m_value);
	}
	if (!target)
	{
		InsertRenderLabel(rect, dc, state, name, min_width, &font);
		return;
	}

	font.SetUnderlined(true);
	// Same link blue the Script Function Editor's preview rows use (ScriptTreeDataViewModel::GetAttr).
	const wxColour link_colour = wxSystemSettings::SelectLightDark(wxColour(0, 102, 204), wxColour(100, 170, 255));
	const int left = rect.x;
	// Full cell height rather than just the text band - a more forgiving click/hover target, and
	// there's nothing else stacked vertically within the row to mis-hit.
	InsertRenderLabel(rect, dc, state, name, 0, &font, &link_colour);
	m_link_rects[m_index] = wxRect(left - m_cell_rect.x, 0, rect.x - left + 2, m_cell_rect.height);
}

std::optional<wxRect> ScriptDataViewRenderer::GetLinkHitRect(long row) const
{
	const auto it = m_link_rects.find(row);
	if (it == m_link_rects.end())
	{
		return std::nullopt;
	}
	return it->second;
}

void ScriptDataViewRenderer::RenderInvalidProperties(wxRect& rect, wxDC* dc, int state)
{
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, "Value:", COLUMN_WIDTH, &font);
	font.SetFamily(wxFONTFAMILY_TELETYPE);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%04X", static_cast<unsigned>(m_value->ToBytes())), 40, &font, wxRED);
}

void ScriptDataViewRenderer::RenderStringProperties(wxRect& rect, wxDC * dc, int state)
{
	const auto& string = dynamic_cast<const Landstalker::ScriptStringEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	std::wstring string_preview = L"<INVALID>";
	if (m_gd && m_gd->GetStringData()->GetStringCount(Landstalker::StringData::Type::MAIN) > static_cast<std::size_t>(m_gd->GetScriptData()->GetStringStart() + string.string))
	{
		string_preview = m_gd->GetStringData()->GetString(Landstalker::StringData::Type::MAIN, m_gd->GetScriptData()->GetStringStart() + string.string);
	}
	InsertRenderLabel(rect, dc, state, "String:", COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrWPrintf(L"%04d", string.string + m_gd->GetScriptData()->GetStringStart()), STRING_ID_WIDTH);
	InsertRenderCheckbox(rect, dc, state, "Clear", string.GetClear(), CLEAR_WIDTH, &font);
	InsertRenderCheckbox(rect, dc, state, "End", string.GetEnd(), END_WIDTH, &font);
	font = dc->GetFont().Italic();
	font.SetFamily(wxFONTFAMILY_TELETYPE);
	// Leave the same inset as the text inside the preview field.
	rect.x += GAP;
	rect.width -= GAP;
	InsertRenderLabel(rect, dc, state, string_preview, 0, &font);
}

void ScriptDataViewRenderer::RenderCutsceneProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& cutscene = dynamic_cast<const Landstalker::ScriptInitiateCutsceneEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Cutscene:"), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%04d", cutscene.cutscene), 40);
	InsertRenderName(rect, dc, state, Landstalker::ScriptData::GetCutsceneDisplayName(cutscene.cutscene), 0);
}

void ScriptDataViewRenderer::RenderSetItemProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& item_set = dynamic_cast<const Landstalker::ScriptItemLoadEntry&>(*m_value);
	std::wstring item_name = m_gd->GetStringData()->GetItemDisplayName(item_set.item);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Slot: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%01d", item_set.slot + 1), SLOT_WIDTH);
	InsertRenderLabel(rect, dc, state, _("Item: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%02d", item_set.item), 40);
	font = dc->GetFont().Italic();
	font.SetFamily(wxFONTFAMILY_TELETYPE);
	InsertRenderLabel(rect, dc, state, item_name, 0, &font);
}

void ScriptDataViewRenderer::RenderSetNumberProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& num_set = dynamic_cast<const Landstalker::ScriptNumLoadEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Number: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%d", num_set.num), 40);
}

void ScriptDataViewRenderer::RenderSetFlagProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& flag_set = dynamic_cast<const Landstalker::ScriptSetFlagEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Flag: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%04d", flag_set.flag), 0);
	font = dc->GetFont().Italic();
	font.SetFamily(wxFONTFAMILY_TELETYPE);
	InsertRenderLabel(rect, dc, state, Landstalker::ScriptData::GetFlagDisplayName(flag_set.flag), 0, &font);
}

void ScriptDataViewRenderer::RenderPlayBGMProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& bgm = dynamic_cast<const Landstalker::ScriptPlayBgmEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("BGM: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%01d", bgm.bgm), 40);
	if (bgm.bgm < Landstalker::ScriptPlayBgmEntry::BGMS.size())
	{
		const auto id = Landstalker::ScriptPlayBgmEntry::BGMS[bgm.bgm];
		const auto name = Landstalker::Labels::Get(Landstalker::Labels::C_SOUNDS, id);
		font = dc->GetFont().Italic();
		font.SetFamily(wxFONTFAMILY_TELETYPE);
		InsertRenderLabel(rect, dc, state, name.value_or(L"Sound " + std::to_wstring(id)), 40, &font);
	}
}

void ScriptDataViewRenderer::RenderSetSpeakerProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& speaker = dynamic_cast<const Landstalker::ScriptSetSpeakerEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Character: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%03X", speaker.chr), 40);
	InsertRenderName(rect, dc, state, m_gd->GetStringData()->GetCharacterDisplayName(speaker.chr), 100);
}

void ScriptDataViewRenderer::RenderSetGlobalSpeakerProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& speaker = dynamic_cast<const Landstalker::ScriptSetGlobalSpeakerEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Character: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%03X", speaker.chr), 40);
	font = dc->GetFont().Italic();
	font.SetFamily(wxFONTFAMILY_TELETYPE);
	InsertRenderLabel(rect, dc, state, m_gd->GetStringData()->GetGlobalCharacterDisplayName(speaker.chr), 100, &font);
}

void ScriptDataViewRenderer::RenderLoadGlobalSpeakerProperties(wxRect& rect, wxDC* dc, int state)
{
	const auto& chr = dynamic_cast<const Landstalker::ScriptGlobalCharLoadEntry&>(*m_value);
	wxFont font = dc->GetFont().Bold();
	InsertRenderLabel(rect, dc, state, _("Slot: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%01d", chr.slot + 1), SLOT_WIDTH);
	InsertRenderLabel(rect, dc, state, _("Character: "), COLUMN_WIDTH, &font);
	InsertRenderLabel(rect, dc, state, Landstalker::StrPrintf("%03X", chr.chr), 40);
	font = dc->GetFont().Italic();
	font.SetFamily(wxFONTFAMILY_TELETYPE);
	InsertRenderLabel(rect, dc, state, m_gd->GetStringData()->GetGlobalCharacterDisplayName(chr.chr), 100, &font);
}

wxSize ScriptDataViewRenderer::GetSize() const
{
	const int height = std::max(m_editor_height + 2 * EDGE, GetTextExtent("Xy").GetHeight() + 6);
	// Let WXCallRender use the entire allocated cell. Reporting the current
	// width as a minimum prevents GTK from shrinking the column on resize.
	return { wxDefaultCoord, height };
}

const Landstalker::ScriptTableEntry* ScriptDataViewRenderer::Entry(long index) const
{
	if (index < 0 || !m_gd || !m_gd->GetScriptData() || !m_gd->GetStringData()) return nullptr;
	const auto script = m_gd->GetScriptData()->GetScript();
	if (!script || static_cast<std::size_t>(index) >= script->GetScriptLineCount()) return nullptr;
	return &script->GetScriptLine(index);
}

bool ScriptDataViewRenderer::SetValue(const wxVariant& value)
{
	m_index = value.IsType("long") ? value.GetLong() : -1;
	return Entry(m_index) != nullptr;
}

bool ScriptDataViewRenderer::GetValue(wxVariant& value) const
{
	if (!Entry(m_index)) return false;
	value = m_index;
	return true;
}

bool ScriptDataViewRenderer::HasEditorCtrl() const
{
	return GetOwner() && GetOwner()->GetModelColumn() == 1;
}

wxWindow* ScriptDataViewRenderer::CreateEditorCtrl(wxWindow* parent, wxRect labelRect, const wxVariant& value)
{
	const auto* entry = value.IsType("long") ? Entry(value.GetLong()) : nullptr;
	if (!entry || !GetOwner() || !GetOwner()->GetOwner()) return nullptr;
	auto* model = dynamic_cast<ScriptDataViewModel*>(GetOwner()->GetOwner()->GetModel());
	if (!model) return nullptr;
	wxWindow* editor = CreateScriptEntryEditor(parent, labelRect, *entry, m_gd, model->IsSegment());
	if (!editor) return nullptr;
	// Toolbar clicks transfer focus before wxEVT_BUTTON is delivered.
	BindDataViewEditorEscapeEnter(editor, this, true);

	wxDataViewColumn* value_column = GetOwner();
	wxDataViewCtrl* dvc = value_column->GetOwner();
	wxDataViewColumn* index_column = dvc->GetColumn(0);
	if (auto* entry_editor = dynamic_cast<ScriptEntryEditorCtrl*>(editor))
	{
		entry_editor->SetIndexCellReference(dvc, m_editingItem, index_column, wxString::Format("%ld", value.GetLong()));
	}
	// GTK may obscure the ID when the cell is wider than the viewport.
	if (index_column)
	{
		wxDataViewItem editing_item = m_editingItem;
		editor->CallAfter([view = wxWeakRef<wxDataViewCtrl>(dvc), editor, editing_item, index_column]()
		{
			if (!view || view->IsBeingDeleted() || view->GetColumnCount() < 2 ||
			    view->GetColumn(0) != index_column || view->GetColumn(1)->GetRenderer()->GetEditorCtrl() != editor) return;
			view->RefreshRect(view->GetItemRect(editing_item, index_column), false);
		});
	}
	return editor;
}

bool ScriptDataViewRenderer::StartEditing(const wxDataViewItem& item, wxRect labelRect)
{
	// See the declaration's comment - refuse to (re-)start editing immediately after a previous
	// session on this renderer just ended, to break a rapid finish/restart cascade that otherwise
	// segfaults. 250ms is comfortably longer than the whole cascade observed via gdb (a handful of
	// cycles within well under a second) but short enough that a deliberate, separate double-click
	// to edit a cell again still works normally.
	if (m_lastEditEndTimeMs > 0 && (wxGetLocalTimeMillis() - m_lastEditEndTimeMs) < 250)
	{
		return false;
	}
	if (!item.IsOk() || GetEditorCtrl() || !HasEditorCtrl()) return false;
	m_editingItem = item;
	return wxDataViewCustomRenderer::StartEditing(item, labelRect);
}

bool ScriptDataViewRenderer::FinishEditing()
{
	m_lastEditEndTimeMs = wxGetLocalTimeMillis();
	return wxDataViewCustomRenderer::FinishEditing();
}

void ScriptDataViewRenderer::CancelEditing()
{
	m_lastEditEndTimeMs = wxGetLocalTimeMillis();
	wxDataViewCustomRenderer::CancelEditing();
}

bool ScriptDataViewRenderer::GetValueFromEditorCtrl(wxWindow* ctrl, wxVariant& value)
{
	const auto* editor = dynamic_cast<ScriptEntryEditorCtrl*>(ctrl);
	if (!editor) return false;
	const auto entry = editor->GetValue();
	if (!entry) return false;
	value = static_cast<long>(entry->ToBytes());
	return true;
}
