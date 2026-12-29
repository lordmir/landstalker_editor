#include <behaviours/BehaviourCommandDataViewRenderer.h>
#include <behaviours/BehaviourCommandEditor.h>
#include <behaviours/BehaviourScriptDataViewModel.h>

#include <algorithm>
#include <stdexcept>

#include <wx/app.h>
#include <wx/dc.h>
#include <wx/msgdlg.h>
#include <wx/settings.h>
#include <wx/time.h>

#include <landstalker/behaviours/BehaviourYamlConverter.h>
#include <landstalker/main/GameData.h>
#include <landstalker/misc/Labels.h>
#include <misc/DataViewEditorKeys.h>

static const int LABEL_WIDTH = 180;
static const int PARAM_NAME_WIDTH = 70;
static const int PARAM_VALUE_WIDTH = 60;

namespace BehaviourCommand
{

std::string Serialise(const Landstalker::Behaviours::Command& cmd)
{
	try
	{
		return Landstalker::BehaviourYamlConverter::ToYaml({ cmd });
	}
	catch (const std::exception& e)
	{
		// The library refuses invalid commands (e.g. a goto whose target was deleted). A
		// comment-only document never deserialises, so the row renders as INVALID and can be
		// re-edited, instead of the exception escaping a wx event handler.
		std::string why = e.what();
		std::replace_if(why.begin(), why.end(), [](char c) { return c == '\n' || c == '\r'; }, ' ');
		return "# invalid: " + why + "\n";
	}
}

std::optional<Landstalker::Behaviours::Command> Deserialise(const std::string& yaml)
{
	try
	{
		const auto cmds = Landstalker::BehaviourYamlConverter::FromYaml(yaml);
		if (cmds.size() == 1)
		{
			return cmds.front();
		}
	}
	catch (const std::exception&)
	{
	}
	return std::nullopt;
}

wxString FormatCoordinate(double value)
{
	// Exact: a coordinate is a whole number of 1/16ths, which 4 decimals always show in full
	// (%g's 6 significant digits would show 4095.9375 as 4095.94).
	// The locale's decimal separator, as the spin control editing it shows.
	wxString text = wxString::Format("%.4f", value + 0.0);
	while (text.EndsWith("0"))
	{
		text.RemoveLast();
	}
	if (text.EndsWith(".") || text.EndsWith(","))
	{
		text.RemoveLast();
	}
	return text == "-0" ? wxString("0") : text;
}

Landstalker::Behaviours::Command MakeDefault(Landstalker::Behaviours::CommandType type)
{
	using namespace Landstalker;
	Behaviours::Command cmd;
	cmd.command = type;
	for (const auto& param : Behaviours::GetCommand(type).params)
	{
		Behaviours::ParameterValue value;
		switch (param.second)
		{
		case Behaviours::ParamType::COORDINATE:
		case Behaviours::ParamType::LONG_COORDINATE:
			value = 0.0;
			break;
		case Behaviours::ParamType::LABEL:
			value = 1;
			break;
		case Behaviours::ParamType::HIGH_CUTSCENE:
			value = 256;
			break;
		default:
			value = 0;
			break;
		}
		cmd.params.push_back({ param.first, value, param.second });
	}
	return cmd;
}

Style GetStyle(Landstalker::Behaviours::CommandType type)
{
	using namespace Landstalker;
	// Categorised by the command's name rather than enumerating all 104 enum values - the names
	// follow consistent naming (Turn*/SetDir*/Move*/...), and this only ever picks a bubble
	// colour, so an imperfect match for a new command is cosmetic.
	const std::string& name = Behaviours::GetCommand(type).name;
	auto starts_with = [&name](const char* prefix)
	{
		return name.rfind(prefix, 0) == 0;
	};
	auto contains = [&name](const char* text)
	{
		return name.find(text) != std::string::npos;
	};
	if (starts_with("Turn") || starts_with("SetDir") || name == "RotatePlayer" || name == "UpdateSpriteFacing")
	{
		return { *wxCYAN, *wxBLACK };
	}
	if (contains("Flag") || contains("Switch") || contains("TileSwap"))
	{
		return { wxColour("MEDIUM SPRING GREEN"), *wxBLACK };
	}
	if (contains("Cutscene") || name == "PrintText" || name == "PlaySound")
	{
		return { wxColour("DARK ORCHID"), *wxWHITE };
	}
	if (contains("Visible") || contains("Hide") || contains("Show") || contains("Flash") ||
		contains("Despawn") || name == "SpecialAnimation")
	{
		return { wxColour("GOLD"), *wxBLACK };
	}
	if (starts_with("Move") || starts_with("Follow") || starts_with("Projectile") ||
		starts_with("Flee") || name == "Jump")
	{
		return { *wxBLUE, *wxWHITE };
	}
	if (starts_with("SetSpeed") || contains("Gravity") || contains("Rotation") || contains("Hostile") ||
		contains("Backwards") || name == "SetEntitySpeed" || name == "SetTargetPosition" ||
		name == "ResetToInitParams")
	{
		return { wxColour("ORANGE"), *wxBLACK };
	}
	if (starts_with("Pause") || starts_with("Wait") || starts_with("GoTo") || starts_with("Repeat") ||
		name == "Freeze")
	{
		return { wxColour("MAROON"), *wxWHITE };
	}
	return { wxColour("DARK SLATE BLUE"), *wxWHITE };
}

} // namespace BehaviourCommand

BehaviourCommandDataViewRenderer::BehaviourCommandDataViewRenderer(wxDataViewCellMode mode, std::function<unsigned int()> row_count,
	std::function<int()> input_sequence_count)
	: wxDataViewCustomRenderer("string", mode, wxALIGN_LEFT),
	  m_row_count(std::move(row_count)),
	  m_input_sequence_count(std::move(input_sequence_count))
{
}

std::string BehaviourCommandDataViewRenderer::InputScriptProblem(const Landstalker::Behaviours::Command& cmd, int input_sequence_count)
{
	using namespace Landstalker;
	if (input_sequence_count < 0 || cmd.command != Behaviours::CommandType::PLAYBACK_INPUT)
	{
		return {};
	}
	// The library's check and wording (it runs again when saving), without the script and
	// command number it prefixes, which a lone command doesn't have.
	const std::string prefix = Behaviours::GetScriptName(0) + " command #1: ";
	try
	{
		Behaviours::ValidateInputScripts({ { 0, { Behaviours::GetScriptName(0), { cmd } } } }, input_sequence_count);
	}
	catch (const std::exception& e)
	{
		const std::string why = e.what();
		return why.rfind(prefix, 0) == 0 ? why.substr(prefix.size()) : why;
	}
	return {};
}

bool BehaviourCommandDataViewRenderer::Render(wxRect rect, wxDC* dc, int state)
{
	if (rect.width <= 0 || rect.height <= 0) return true;
	rect.Deflate(0, 1);
	wxFont bold = dc->GetFont().Bold();
	if (!m_value)
	{
		InsertRenderBubble(rect, dc, state, "INVALID", *wxRED, LABEL_WIDTH, &bold, wxWHITE);
		return true;
	}
	const auto& def = Landstalker::Behaviours::GetCommand(m_value->command);
	const auto style = BehaviourCommand::GetStyle(m_value->command);
	InsertRenderBubble(rect, dc, state, def.name, style.bg, LABEL_WIDTH, &bold, &style.fg);
	for (const auto& param : m_value->params)
	{
		if (rect.width <= 0) break;
		RenderParameter(rect, dc, state, param);
	}
	return true;
}

void BehaviourCommandDataViewRenderer::RenderParameter(wxRect& rect, wxDC* dc, int state, const Landstalker::Behaviours::Parameter& param)
{
	using namespace Landstalker;
	wxFont bold = dc->GetFont().Bold();
	wxFont italic_tt = dc->GetFont().Italic();
	italic_tt.SetFamily(wxFONTFAMILY_TELETYPE);

	const auto& name = std::get<0>(param);
	const auto& value = std::get<1>(param);
	const auto type = std::get<2>(param);
	const int int_value = std::holds_alternative<int>(value) ? std::get<int>(value) : 0;

	InsertRenderLabel(rect, dc, state, wxString(name) + ":", PARAM_NAME_WIDTH, &bold);
	switch (type)
	{
	case Behaviours::ParamType::COORDINATE:
	case Behaviours::ParamType::LONG_COORDINATE:
		InsertRenderLabel(rect, dc, state,
			BehaviourCommand::FormatCoordinate(std::holds_alternative<double>(value) ? std::get<double>(value) : 0.0),
			PARAM_VALUE_WIDTH);
		break;
	case Behaviours::ParamType::LABEL:
	{
		// The target's command number. Behaviours::Pack() refuses a dangling target when the
		// project is saved - flag it in red the moment it becomes dangling (e.g. after deleting
		// the target row).
		const bool valid = int_value >= 1 && int_value <= static_cast<int>(m_row_count ? m_row_count() : 0);
		InsertRenderLabel(rect, dc, state, StrPrintf("%d", int_value), PARAM_VALUE_WIDTH,
			nullptr, valid ? nullptr : wxRED);
		break;
	}
	case Behaviours::ParamType::INPUT_SCRIPT:
	{
		// Saving refuses a sequence the input playback table lacks (PlaybackInput would run
		// past the table's end): red, as for a dangling goto.
		const int sequences = m_input_sequence_count ? m_input_sequence_count() : -1;
		const bool valid = sequences < 0 || int_value < sequences;
		InsertRenderLabel(rect, dc, state, StrPrintf("%d", int_value), PARAM_VALUE_WIDTH,
			nullptr, valid ? nullptr : wxRED);
		if (Labels::Exists(Labels::C_INPUT_SCRIPT, int_value))
		{
			InsertRenderLabel(rect, dc, state, *Labels::Get(Labels::C_INPUT_SCRIPT, int_value), 100, &italic_tt);
		}
		break;
	}
	case Behaviours::ParamType::SPRITE_SLOT:
	{
		// Saving into the game refuses a slot its sprite table lacks (SpriteData's write back):
		// red, as for a dangling goto.
		const bool valid = int_value < BehaviourScriptDataViewModel::GAME_SPRITE_SLOTS;
		InsertRenderLabel(rect, dc, state, StrPrintf("%d", int_value), PARAM_VALUE_WIDTH,
			nullptr, valid ? nullptr : wxRED);
		break;
	}
	case Behaviours::ParamType::FLAG:
		InsertRenderLabel(rect, dc, state, StrPrintf("%04d", int_value), PARAM_VALUE_WIDTH);
		InsertRenderLabel(rect, dc, state, ScriptData::GetFlagDisplayName(int_value), 100, &italic_tt);
		break;
	case Behaviours::ParamType::SOUND:
		InsertRenderLabel(rect, dc, state, StrPrintf("%d", int_value), PARAM_VALUE_WIDTH);
		if (Labels::Exists(Labels::C_SOUNDS, int_value))
		{
			InsertRenderLabel(rect, dc, state, *Labels::Get(Labels::C_SOUNDS, int_value), 100, &italic_tt);
		}
		break;
	case Behaviours::ParamType::LOW_CUTSCENE:
	case Behaviours::ParamType::HIGH_CUTSCENE:
		InsertRenderLabel(rect, dc, state, StrPrintf("%d", int_value), PARAM_VALUE_WIDTH);
		InsertRenderLabel(rect, dc, state, ScriptData::GetCutsceneDisplayName(int_value), 100, &italic_tt);
		break;
	default:
		InsertRenderLabel(rect, dc, state, StrPrintf("%d", int_value), PARAM_VALUE_WIDTH);
		break;
	}
}

void BehaviourCommandDataViewRenderer::InsertRenderLabel(wxRect& rect, wxDC* dc, int state, const wxString& text, int min_width, const wxFont* font, const wxColour* text_colour)
{
	if (rect.width <= 0) return;
	wxFont orig_font;
	if (font)
	{
		orig_font = dc->GetFont();
		dc->SetFont(*font);
	}
	auto extent = dc->GetTextExtent(text);
	int y_offset = std::max((rect.GetHeight() - extent.GetHeight()) / 2, 0);
	rect.y += y_offset;

	// See ScriptDataViewRenderer::InsertRenderBubble()'s comment: RenderText() on GTK ignores
	// `dc`, so forcing a colour needs the attribute override, not just dc->SetTextForeground().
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
	RenderText(text, 2, rect, dc, state);
	if (text_colour)
	{
		SetAttr(orig_attr);
		dc->SetTextForeground(orig_dc_colour);
	}

	rect.y -= y_offset;
	int new_width = std::max(extent.GetWidth() + 2, min_width);
	rect.x += new_width;
	rect.width -= new_width;
	if (font)
	{
		dc->SetFont(orig_font);
	}
}

void BehaviourCommandDataViewRenderer::InsertRenderBubble(wxRect& rect, wxDC* dc, int state, const wxString& text, const wxColour& colour, int min_width, const wxFont* font, const wxColour* text_colour)
{
	wxFont orig_font = dc->GetFont();
	if (font)
	{
		dc->SetFont(*font);
	}
	auto extent = dc->GetTextExtent(text);
	wxRect draw_rect = rect;

	draw_rect.width = std::min(extent.GetWidth() + 4, std::max(0, rect.width - 2));
	draw_rect.x += 2;

	// Skip the bubble fill while selected so the native selection highlight stays legible -
	// see ScriptDataViewRenderer::InsertRenderBubble()'s comment for the GTK rationale.
	const bool selected = (state & wxDATAVIEW_CELL_SELECTED) != 0;
	if (!selected)
	{
		wxDCBrushChanger brush(*dc, wxBrush(colour));
		wxDCPenChanger pen(*dc, *wxTRANSPARENT_PEN);
		dc->DrawRoundedRectangle(draw_rect, 3);
	}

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
	RenderText(text, 2, draw_rect, dc, state);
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

wxSize BehaviourCommandDataViewRenderer::GetSize() const
{
	// GTK can report zero during layout. Keep each view's last usable width independently.
	const int width = GetOwner() ? GetOwner()->GetWidth() : 0;
	if (width >= 200) m_lastWidth = width;
	return { m_lastWidth, GetTextExtent("Xy").GetHeight() + 4 };
}

bool BehaviourCommandDataViewRenderer::SetValue(const wxVariant& value)
{
	// A renderer serves every visible row. Hover and scrolling revisit many different commands.
	const wxString raw = value.GetString();
	auto found = m_parsed.find(raw);
	if (found == m_parsed.end())
	{
		if (m_parsed.size() >= Landstalker::Behaviours::MAX_SCRIPT_BYTES) m_parsed.clear();
		found = m_parsed.emplace(raw, BehaviourCommand::Deserialise(std::string(raw.utf8_str()))).first;
	}
	m_value = found->second;
	return true;
}

bool BehaviourCommandDataViewRenderer::GetValue(wxVariant& value) const
{
	if (m_value)
	{
		// FromUTF8 - see BehaviourScriptDataViewModel::GetValueByRow()'s comment.
		value = wxString::FromUTF8(BehaviourCommand::Serialise(*m_value));
		return true;
	}
	return false;
}

bool BehaviourCommandDataViewRenderer::HasEditorCtrl() const
{
	return true;
}

wxWindow* BehaviourCommandDataViewRenderer::CreateEditorCtrl(wxWindow* parent, wxRect labelRect, const wxVariant& value)
{
	auto cmd = BehaviourCommand::Deserialise(std::string(value.GetString().utf8_str()));
	if (!cmd)
	{
		// An unparseable row still needs a functional editor - hand it a default command so the
		// user can rebuild the row rather than being locked out of it.
		cmd = BehaviourCommand::MakeDefault(Landstalker::Behaviours::CommandType::PAUSE);
	}
	auto* editor = new BehaviourCommandEditorCtrl(parent, labelRect, *cmd,
		static_cast<int>(m_row_count ? m_row_count() : 0), m_input_sequence_count ? m_input_sequence_count() : -1);
	editor->SetRenderer(this);
	BindDataViewEditorEscapeEnter(editor, this);

	// Same Index-cell handling as ScriptDataViewRenderer::CreateEditorCtrl() (self-drawn index
	// copy in the strip the editor overlaps + a deferred explicit repaint) - see the comments
	// there and in ScriptEntryEditorCtrl.
	wxDataViewColumn* command_column = GetOwner();
	wxDataViewCtrl* dvc = command_column->GetOwner();
	wxDataViewColumn* index_column = dvc->GetColumn(0);
	// The virtual list model's item ID is row + 1, which is exactly the 1-based instruction
	// number the Index column displays.
	editor->SetIndexCellReference(dvc, m_editingItem, index_column,
		wxString::Format("%ld", static_cast<long>(reinterpret_cast<std::intptr_t>(m_editingItem.GetID()))));
	if (index_column)
	{
		wxDataViewItem editing_item = m_editingItem;
		editor->CallAfter([editor, dvc, editing_item, index_column]()
		{
			if (!editor->IsShownOnScreen() || dvc->GetColumnCount() < 2 ||
			    dvc->GetColumn(0) != index_column || dvc->GetColumn(1)->GetRenderer()->GetEditorCtrl() != editor) return;
			dvc->RefreshRect(dvc->GetItemRect(editing_item, index_column));
		});
	}
	return editor;
}

bool BehaviourCommandDataViewRenderer::StartEditing(const wxDataViewItem& item, wxRect labelRect)
{
	// See ScriptDataViewRenderer::StartEditing()'s comment - debounce a rapid finish/restart
	// cascade that otherwise races editor teardown and segfaults on GTK.
	if (m_lastEditEndTimeMs > 0 && (wxGetLocalTimeMillis() - m_lastEditEndTimeMs) < 250)
	{
		return false;
	}
	m_editingItem = item;
	return wxDataViewCustomRenderer::StartEditing(item, labelRect);
}

bool BehaviourCommandDataViewRenderer::FinishEditing()
{
	m_lastEditEndTimeMs = wxGetLocalTimeMillis();
	return wxDataViewCustomRenderer::FinishEditing();
}

void BehaviourCommandDataViewRenderer::CancelEditing()
{
	m_lastEditEndTimeMs = wxGetLocalTimeMillis();
	wxDataViewCustomRenderer::CancelEditing();
}

bool BehaviourCommandDataViewRenderer::GetValueFromEditorCtrl(wxWindow* ctrl, wxVariant& value)
{
	auto* editor = dynamic_cast<BehaviourCommandEditorCtrl*>(ctrl);
	if (!editor)
	{
		return false;
	}
	// Not Serialise(): an edit the library refuses is reported and rejected rather than
	// committed as an INVALID row. CollectCommand() keeps values in range and on 1/16ths, so
	// this is a backstop.
	try
	{
		const auto cmd = editor->GetValue();
		const std::string input_problem = InputScriptProblem(cmd, m_input_sequence_count ? m_input_sequence_count() : -1);
		if (!input_problem.empty())
		{
			throw std::runtime_error(input_problem);
		}
		// FromUTF8 - see BehaviourScriptDataViewModel::GetValueByRow()'s comment.
		value = wxString::FromUTF8(Landstalker::BehaviourYamlConverter::ToYaml({ cmd }));
	}
	catch (const std::exception& e)
	{
		// Deferred: this runs inside FinishEditing() (often from the editor's focus loss), and
		// a modal dialog shown while the editor still exists would move the focus again and
		// re-enter it. Returning false discards the edit, leaving the row as it was.
		const wxString message = wxString::FromUTF8(e.what());
		wxTheApp->CallAfter([message]()
		{
			wxMessageBox(message + "\n\nThe edit was not applied.", "Invalid behaviour command", wxOK | wxICON_ERROR);
		});
		return false;
	}
	return true;
}
