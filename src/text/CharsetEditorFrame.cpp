#include <text/CharsetEditorFrame.h>

#include <algorithm>
#include <array>
#include <wx/sizer.h>
#include <wx/wupdlock.h>

#include <landstalker/main/RomLabels.h>
#include <landstalker/misc/Utils.h>
#include <main/ImageBufferWx.h>

namespace {

std::filesystem::path NativePath(const wxString& path)
{
#ifdef _WIN32
	return path.ToStdWstring();
#else
	return path.ToStdString(wxConvUTF8);
#endif
}

enum MenuIDs
{
	ID_FILE_EXPORT_YML = 20000,
	ID_FILE_IMPORT_YML
};

const int GLYPH_SCALE = 2;
const int MAX_CODE = 256;

// Do not feed user-supplied decimal strings to throwing integer conversions.
int ControlValueOf(const std::wstring& value)
{
	if (value.empty()) return -1;
	int result = 0;
	for (wchar_t c : value)
	{
		if (c < L'0' || c > L'9') return -1;
		result = result * 10 + (c - L'0');
		if (result > 255) return -1;
	}
	return result;
}

void SetIfChanged(wxDataViewListCtrl* view, int row, int column, const wxString& text)
{
	if (view->GetTextValue(row, column) != text) view->SetTextValue(text, row, column);
}

// The character a code maps to in the given charset, or blank when it maps to nothing.
wxString LookupGlyph(const Landstalker::LSString::CharacterSet& charset, int code)
{
	if (code < 0 || code > 0xFF)
	{
		return wxString();
	}
	const auto it = charset.find(static_cast<uint8_t>(code));
	return (it == charset.cend()) ? wxString() : wxString(it->second);
}

} // namespace

CharsetEditorFrame::CharsetEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	m_mgr.SetManagedWindow(this);

	m_notebook = new wxNotebook(this, wxID_ANY);
	m_notebook->AddPage(CreateFontPage(FontPage::MAIN), "Main Font");
	m_notebook->AddPage(CreateFontPage(FontPage::MENU), "Menu Font");
	m_notebook->AddPage(CreateFontPage(FontPage::INTRO), "Intro Font");
	m_notebook->AddPage(CreateFontPage(FontPage::CREDITS), "End Credits Font");
	m_notebook->AddPage(CreateControlCharPage(), "Control Characters");
	m_notebook->AddPage(CreateConstantPage(), "Constants");
	m_notebook->AddPage(CreateDiacriticPage(), "Diacritics");

	m_notebook->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent& event) {
		ShowFontPage(event.GetSelection());
		event.Skip();
	});
	m_mgr.AddPane(m_notebook, wxAuiPaneInfo().CenterPane());
	m_mgr.Update();
}

CharsetEditorFrame::~CharsetEditorFrame()
{
	m_mgr.UnInit();
}

wxWindow* CharsetEditorFrame::CreateFontPage(FontPage page)
{
	auto* view = new wxDataViewListCtrl(m_notebook, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxDV_ROW_LINES | wxDV_VERT_RULES);
	view->AppendTextColumn("Code", wxDATAVIEW_CELL_INERT, 100, wxALIGN_RIGHT);
	view->AppendBitmapColumn("Glyph", 1, wxDATAVIEW_CELL_INERT, 80, wxALIGN_CENTER);
	view->AppendTextColumn("Character(s)", wxDATAVIEW_CELL_EDITABLE, -1, wxALIGN_LEFT);
	view->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, &CharsetEditorFrame::OnFontValueChanged, this);
	m_font_views[page] = view;
	return view;
}

wxWindow* CharsetEditorFrame::CreateControlCharPage()
{
	m_control_view = new wxDataViewListCtrl(m_notebook, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxDV_ROW_LINES | wxDV_VERT_RULES);
	m_control_view->AppendTextColumn("Name", wxDATAVIEW_CELL_INERT, 250, wxALIGN_LEFT);
	m_control_view->AppendTextColumn("Value", wxDATAVIEW_CELL_EDITABLE, -1, wxALIGN_LEFT);
	m_control_view->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, &CharsetEditorFrame::OnControlValueChanged, this);
	return m_control_view;
}

wxWindow* CharsetEditorFrame::CreateConstantPage()
{
	m_constant_view = new wxDataViewListCtrl(m_notebook, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxDV_ROW_LINES | wxDV_VERT_RULES);
	m_constant_view->AppendTextColumn("Name", wxDATAVIEW_CELL_EDITABLE, 250, wxALIGN_LEFT);
	m_constant_view->AppendTextColumn("Value", wxDATAVIEW_CELL_EDITABLE, 80, wxALIGN_RIGHT);
	// Which charset a constant indexes depends on where the game uses it, which the name alone
	// does not tell us, so show the character its value maps to in both rather than guess. A
	// blank means the code is not a printable character in that charset - control codes, mostly.
	m_constant_view->AppendTextColumn("Main Font", wxDATAVIEW_CELL_INERT, 100, wxALIGN_LEFT);
	m_constant_view->AppendTextColumn("Menu Font", wxDATAVIEW_CELL_INERT, -1, wxALIGN_LEFT);
	m_constant_view->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, &CharsetEditorFrame::OnConstantValueChanged, this);
	return m_constant_view;
}

wxWindow* CharsetEditorFrame::CreateDiacriticPage()
{
	auto* panel = new wxPanel(m_notebook, wxID_ANY);
	auto* sizer = new wxBoxSizer(wxVERTICAL);
	m_diacritic_view = new wxDataViewListCtrl(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize,
		wxDV_ROW_LINES | wxDV_VERT_RULES);
	m_diacritic_view->AppendTextColumn("Diacritic Mark", wxDATAVIEW_CELL_EDITABLE, 150, wxALIGN_LEFT);
	m_diacritic_view->AppendTextColumn("Base Character", wxDATAVIEW_CELL_EDITABLE, 150, wxALIGN_LEFT);
	m_diacritic_view->AppendTextColumn("Combined Character", wxDATAVIEW_CELL_EDITABLE, -1, wxALIGN_LEFT);
	m_diacritic_view->Bind(wxEVT_DATAVIEW_ITEM_EDITING_DONE, [this](wxDataViewEvent& event) {
		event.Skip();
		if (event.IsEditCancelled() || !event.GetItem().IsOk() || !event.GetDataViewColumn()) return;
		const auto column = event.GetDataViewColumn()->GetModelColumn();
		const int row = m_diacritic_view->ItemToRow(event.GetItem());
		if (row < 0 || row >= m_diacritic_view->GetItemCount()) return;
		const auto value = event.GetValue().GetString();
		// Delete removes a rule. Clearing a single field would silently drop it on save.
		if (value.empty())
		{
			event.Veto();
			return;
		}
		if (column > 1) return;
		const auto other = m_diacritic_view->GetTextValue(row, 1 - column);
		if (other.empty()) return;
		for (int i = 0; i < m_diacritic_view->GetItemCount(); ++i)
		{
			if (i != row && m_diacritic_view->GetTextValue(i, column) == value &&
			    m_diacritic_view->GetTextValue(i, 1 - column) == other)
			{
				event.Veto();
				wxBell();
				return;
			}
		}
	});
	m_diacritic_view->Bind(wxEVT_DATAVIEW_ITEM_VALUE_CHANGED, &CharsetEditorFrame::OnDiacriticValueChanged, this);
	sizer->Add(m_diacritic_view, 1, wxEXPAND | wxALL, 2);
	auto* buttons = new wxBoxSizer(wxHORIZONTAL);
	auto* add_btn = new wxButton(panel, wxID_ANY, "Add");
	m_delete = new wxButton(panel, wxID_ANY, "Delete");
	m_delete->Disable();
	m_diacritic_view->Bind(wxEVT_DATAVIEW_SELECTION_CHANGED, [this](wxDataViewEvent& event) {
		m_delete->Enable(m_diacritic_view->GetSelectedRow() != wxNOT_FOUND);
		event.Skip();
	});
	add_btn->Bind(wxEVT_BUTTON, &CharsetEditorFrame::OnAddDiacritic, this);
	m_delete->Bind(wxEVT_BUTTON, &CharsetEditorFrame::OnDeleteDiacritic, this);
	buttons->Add(add_btn, 0, wxALL, 2);
	buttons->Add(m_delete, 0, wxALL, 2);
	sizer->Add(buttons, 0, wxALIGN_LEFT);
	panel->SetSizer(sizer);
	return panel;
}

bool CharsetEditorFrame::Open()
{
	if (!m_gd || !m_gd->GetStringData())
	{
		return false;
	}
	CommitPendingEdits();
	m_charsets = m_gd->GetStringData()->GetCharsets();
	Populate();
	return true;
}

void CharsetEditorFrame::CommitPendingEdits()
{
	if (!m_gd) return;
	auto finish = [](wxDataViewListCtrl* view) {
		for (unsigned col = 0; col < view->GetColumnCount(); ++col)
		{
			auto* renderer = view->GetColumn(col)->GetRenderer();
			if (renderer->GetEditorCtrl()) renderer->FinishEditing();
		}
	};
	for (const auto& entry : m_font_views) finish(entry.second);
	finish(m_control_view);
	finish(m_constant_view);
	finish(m_diacritic_view);
}

void CharsetEditorFrame::ClearGameData()
{
	EditorFrame::ClearGameData();
	m_loaded_fonts.clear();
	m_charsets = {};
	m_delete->Disable();
	for (auto& view : m_font_views)
	{
		view.second->DeleteAllItems();
	}
	m_control_view->DeleteAllItems();
	m_constant_view->DeleteAllItems();
	m_diacritic_view->DeleteAllItems();
	m_control_names.clear();
	m_constant_rows.clear();
}

void CharsetEditorFrame::Populate()
{
	wxWindowUpdateLocker lock(m_notebook);
	m_updating = true;
	m_loaded_fonts.clear();
	ShowFontPage(m_notebook->GetSelection());
	PopulateControlChars();
	PopulateConstants();
	PopulateDiacritics();
	m_updating = false;
}

void CharsetEditorFrame::ShowFontPage(int selection)
{
	if (!m_gd || selection < 0 || selection >= static_cast<int>(m_notebook->GetPageCount())) return;
	for (const auto& [page, view] : m_font_views)
	{
		if (view == m_notebook->GetPage(selection) && m_loaded_fonts.insert(page).second)
		{
			wxWindowUpdateLocker lock(view);
			PopulateFontPage(page);
			break;
		}
	}
}

Landstalker::LSString::CharacterSet& CharsetEditorFrame::GetCharsetFor(FontPage page)
{
	switch (page)
	{
	case FontPage::MENU:
		return m_charsets.menu;
	case FontPage::INTRO:
		return m_charsets.intro;
	case FontPage::CREDITS:
		return m_charsets.credits;
	case FontPage::MAIN:
	default:
		return m_charsets.main;
	}
}

wxBitmap CharsetEditorFrame::RenderGlyph(const std::shared_ptr<Landstalker::Tileset>& font,
	const std::vector<std::shared_ptr<Landstalker::Palette>>& palettes, int glyph_index) const
{
	if (font == nullptr || glyph_index < 0 || glyph_index >= static_cast<int>(font->GetTileCount()))
	{
		return wxBitmap();
	}
	const int w = static_cast<int>(font->GetTileWidth());
	const int h = static_cast<int>(font->GetTileHeight());
	if (w <= 0 || h <= 0) return wxBitmap();
	ImageBufferWx buf(w, h);
	buf.InsertTile(0, 0, 0, Landstalker::Tile(static_cast<uint16_t>(glyph_index)), *font);
	wxImage img = buf.MakeImage(palettes);
	img.Rescale(w * GLYPH_SCALE, h * GLYPH_SCALE);
	return wxBitmap(img);
}

int CharsetEditorFrame::FirstCode(FontPage page)
{
	return (page == FontPage::CREDITS) ? 1 : 0;
}

int CharsetEditorFrame::CodeForRow(FontPage page, int row)
{
	return row + FirstCode(page);
}

int CharsetEditorFrame::GlyphIndexForCode(FontPage page, int code)
{
	return (page == FontPage::CREDITS) ? code - 1 : code;
}

void CharsetEditorFrame::PopulateFontPage(FontPage page)
{
	auto* view = m_font_views[page];
	view->DeleteAllItems();
	if (!m_gd)
	{
		return;
	}
	const auto& charset = GetCharsetFor(page);
	std::string name;
	switch (page)
	{
	case FontPage::MAIN:
		name = Landstalker::RomLabels::Graphics::MAIN_FONT;
		break;
	case FontPage::MENU:
		name = Landstalker::RomLabels::Graphics::INV_FONT;
		break;
	case FontPage::INTRO:
		name = Landstalker::RomLabels::Tilesets::INTRO_FONT;
		break;
	case FontPage::CREDITS:
		name = Landstalker::RomLabels::Graphics::END_CREDITS_FONT;
		break;
	}
	const auto& tilesets = m_gd->GetAllTilesets();
	const auto entry = tilesets.find(name);
	const auto tileset = entry != tilesets.end() ? entry->second : nullptr;
	const auto font = tileset ? tileset->GetData() : nullptr;
	const auto palette = tileset ? m_gd->GetPalette(tileset->GetDefaultPalette()) : nullptr;
	std::vector<std::shared_ptr<Landstalker::Palette>> palettes{
		palette && palette->GetData() ? palette->GetData() : std::make_shared<Landstalker::Palette>()
	};
	if (font != nullptr)
	{
		view->SetRowHeight(std::max(FromDIP(22), static_cast<int>(font->GetTileHeight()) * GLYPH_SCALE + FromDIP(4)));
	}
	// List every possible code, not just those with glyphs, so codepoints without
	// a corresponding glyph (e.g. the end credit logo codes) can still be mapped.
	for (int code = FirstCode(page); code < MAX_CODE; ++code)
	{
		wxVector<wxVariant> row;
		row.push_back(wxVariant(wxString::Format("%d (0x%02X)", code, code)));
		wxVariant glyph;
		glyph << RenderGlyph(font, palettes, GlyphIndexForCode(page, code));
		row.push_back(glyph);
		auto it = charset.find(static_cast<uint8_t>(code));
		row.push_back(wxVariant(it != charset.end() ? wxString(it->second) : wxString()));
		view->AppendItem(row);
	}
}

void CharsetEditorFrame::PopulateControlChars()
{
	m_control_view->DeleteAllItems();
	m_control_names.clear();
	if (!m_gd)
	{
		return;
	}
	std::vector<std::pair<std::string, int>> ordered;
	for (const auto& entry : m_charsets.control_chars)
	{
		ordered.emplace_back(entry.first, ControlValueOf(entry.second));
	}
	std::sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
		if ((a.second < 0) != (b.second < 0)) return a.second >= 0;
		return a.second != b.second ? a.second < b.second : a.first < b.first;
	});
	for (const auto& entry : ordered)
	{
		m_control_names.push_back(entry.first);
		wxVector<wxVariant> row;
		row.push_back(wxVariant(wxString(entry.first)));
		row.push_back(wxVariant(wxString(m_charsets.control_chars.at(entry.first))));
		m_control_view->AppendItem(row);
	}
}

void CharsetEditorFrame::PopulateConstants()
{
	m_constant_view->DeleteAllItems();
	m_constant_rows.clear();
	if (!m_gd)
	{
		return;
	}
	for (std::size_t i = 0; i < m_charsets.constants.size(); ++i)
	{
		m_constant_rows.push_back(i);
	}
	// Listed in value order, matching the generated charset_*.inc include file.
	const auto& constants = m_charsets.constants;
	std::stable_sort(m_constant_rows.begin(), m_constant_rows.end(),
		[&constants](std::size_t lhs, std::size_t rhs)
		{
			if (constants[lhs].value != constants[rhs].value)
			{
				return constants[lhs].value < constants[rhs].value;
			}
			return constants[lhs].name < constants[rhs].name;
		});
	for (const auto index : m_constant_rows)
	{
		wxVector<wxVariant> row;
		row.push_back(wxVariant(wxString(constants[index].name)));
		row.push_back(wxVariant(wxString::Format("%d", constants[index].value)));
		row.push_back(wxVariant(LookupGlyph(m_charsets.main, constants[index].value)));
		row.push_back(wxVariant(LookupGlyph(m_charsets.menu, constants[index].value)));
		m_constant_view->AppendItem(row);
	}
}

void CharsetEditorFrame::PopulateDiacritics()
{
	m_diacritic_view->DeleteAllItems();
	if (!m_gd)
	{
		return;
	}
	std::vector<std::array<std::wstring, 3>> rows;
	for (const auto& mark : m_charsets.diacritics)
	{
		for (const auto& combo : mark.second)
		{
			rows.push_back({ mark.first, combo.first, combo.second });
		}
	}
	std::sort(rows.begin(), rows.end());
	for (const auto& entry : rows)
	{
		wxVector<wxVariant> row;
		row.push_back(wxVariant(wxString(entry[0])));
		row.push_back(wxVariant(wxString(entry[1])));
		row.push_back(wxVariant(wxString(entry[2])));
		m_diacritic_view->AppendItem(row);
	}
}

void CharsetEditorFrame::OnFontValueChanged(wxDataViewEvent& evt)
{
	auto* view = static_cast<wxDataViewListCtrl*>(evt.GetEventObject());
	auto page_it = std::find_if(m_font_views.begin(), m_font_views.end(),
		[view](const auto& entry) { return entry.second == view; });
	if (page_it == m_font_views.end() || !m_gd || m_updating || !m_loaded_fonts.count(page_it->first))
	{
		return;
	}
	int row = view->ItemToRow(evt.GetItem());
	if (row < 0 || row >= view->GetItemCount()) return;
	auto& charset = GetCharsetFor(page_it->first);
	// Rows are not codes: the credits page starts listing at code 1.
	const int code = CodeForRow(page_it->first, row);
	auto mapping = view->GetTextValue(row, 2).ToStdWstring();
	if (mapping.empty())
	{
		charset.erase(static_cast<uint8_t>(code));
	}
	else
	{
		charset[static_cast<uint8_t>(code)] = mapping;
	}
	if (page_it->first == FontPage::MAIN || page_it->first == FontPage::MENU)
	{
		m_updating = true;
		const int column = page_it->first == FontPage::MAIN ? 2 : 3;
		for (std::size_t i = 0; i < m_constant_rows.size(); ++i)
		{
			if (m_charsets.constants[m_constant_rows[i]].value == code)
				SetIfChanged(m_constant_view, i, column, LookupGlyph(charset, code));
		}
		m_updating = false;
	}
	ApplyToGameData();
	evt.Skip();
}

void CharsetEditorFrame::UpdateControlValues()
{
	for (std::size_t i = 0; i < m_control_names.size(); ++i)
		SetIfChanged(m_control_view, i, 1, wxString(m_charsets.control_chars.at(m_control_names[i])));
}

void CharsetEditorFrame::UpdateConstantRow(int row)
{
	const auto& constant = m_charsets.constants[m_constant_rows[row]];
	SetIfChanged(m_constant_view, row, 0, wxString(constant.name));
	SetIfChanged(m_constant_view, row, 1, wxString::Format("%d", constant.value));
	SetIfChanged(m_constant_view, row, 2, LookupGlyph(m_charsets.main, constant.value));
	SetIfChanged(m_constant_view, row, 3, LookupGlyph(m_charsets.menu, constant.value));
}

void CharsetEditorFrame::OnControlValueChanged(wxDataViewEvent& evt)
{
	if (!m_gd || m_updating) return;
	const int row = m_control_view->ItemToRow(evt.GetItem());
	if (row < 0 || row >= static_cast<int>(m_control_names.size())) return;
	const auto& name = m_control_names[row];
	const auto value = m_control_view->GetTextValue(row, 1).ToStdWstring();
	const int number = ControlValueOf(value);
	m_updating = true;
	if (name == "STRING_BEGIN")
	{
		if (number >= 0)
		{
			Landstalker::Charset::SetStringBegin(m_charsets, static_cast<uint8_t>(number));
			for (std::size_t i = 0; i < m_constant_rows.size(); ++i)
				if (m_charsets.constants[m_constant_rows[i]].name == "CHR_STR_BEGIN") UpdateConstantRow(i);
		}
	}
	else if (!value.empty() && (number >= 0 || value.find_first_not_of(L"0123456789") != std::wstring::npos))
	{
		m_charsets.control_chars[name] = value;
	}
	UpdateControlValues();
	m_updating = false;
	ApplyToGameData();
	evt.Skip();
}

void CharsetEditorFrame::OnConstantValueChanged(wxDataViewEvent& evt)
{
	if (!m_gd || m_updating) return;
	const int row = m_constant_view->ItemToRow(evt.GetItem());
	if (row < 0 || row >= static_cast<int>(m_constant_rows.size())) return;
	auto& constant = m_charsets.constants[m_constant_rows[row]];
	auto name = m_constant_view->GetTextValue(row, 0).ToStdString(wxConvUTF8);
	if (name.rfind("CHR_", 0) != 0) name = "CHR_" + name;
	if (Landstalker::Charset::IsConstantName(name) &&
		std::none_of(m_charsets.constants.begin(), m_charsets.constants.end(),
			[&](const auto& c) { return &c != &constant && c.name == name; }))
	{
		constant.name = name;
	}
	const int value = ControlValueOf(m_constant_view->GetTextValue(row, 1).ToStdWstring());
	if (value >= 0) constant.value = value;
	m_updating = true;
	if (constant.name == "CHR_STR_BEGIN")
	{
		Landstalker::Charset::SetStringBegin(m_charsets, static_cast<uint8_t>(constant.value));
		UpdateControlValues();
	}
	UpdateConstantRow(row);
	m_updating = false;
	ApplyToGameData();
	evt.Skip();
}

void CharsetEditorFrame::OnDiacriticValueChanged(wxDataViewEvent& evt)
{
	if (!m_gd)
	{
		return;
	}
	if (m_updating || !evt.GetItem().IsOk()) return;
	RebuildDiacriticsFromGrid();
	ApplyToGameData();
	evt.Skip();
}

void CharsetEditorFrame::OnAddDiacritic(wxCommandEvent& /*evt*/)
{
	if (!m_gd) return;
	CommitPendingEdits();
	wxVector<wxVariant> row;
	row.push_back(wxVariant(wxString()));
	row.push_back(wxVariant(wxString()));
	row.push_back(wxVariant(wxString()));
	m_diacritic_view->AppendItem(row);
	const auto item = m_diacritic_view->RowToItem(m_diacritic_view->GetItemCount() - 1);
	m_diacritic_view->Select(item);
	m_diacritic_view->EnsureVisible(item);
	m_diacritic_view->SetFocus();
	m_diacritic_view->EditItem(item, m_diacritic_view->GetColumn(0));
}

void CharsetEditorFrame::OnDeleteDiacritic(wxCommandEvent& /*evt*/)
{
	CommitPendingEdits();
	int row = m_diacritic_view->GetSelectedRow();
	if (row == wxNOT_FOUND)
	{
		return;
	}
	m_diacritic_view->DeleteItem(row);
	const int count = m_diacritic_view->GetItemCount();
	if (count) m_diacritic_view->SelectRow(std::min(row, count - 1));
	m_delete->Enable(count != 0);
	if (m_gd)
	{
		RebuildDiacriticsFromGrid();
		ApplyToGameData();
	}
}

void CharsetEditorFrame::RebuildDiacriticsFromGrid()
{
	m_charsets.diacritics.clear();
	for (int row = 0; row < m_diacritic_view->GetItemCount(); ++row)
	{
		auto mark = m_diacritic_view->GetTextValue(row, 0).ToStdWstring();
		auto base = m_diacritic_view->GetTextValue(row, 1).ToStdWstring();
		auto combined = m_diacritic_view->GetTextValue(row, 2).ToStdWstring();
		if (!mark.empty() && !base.empty() && !combined.empty())
		{
			m_charsets.diacritics[mark][base] = combined;
		}
	}
}

void CharsetEditorFrame::ApplyToGameData()
{
	if (m_gd && m_gd->GetStringData() && m_gd->GetStringData()->GetCharsets() != m_charsets)
	{
		m_gd->GetStringData()->SetCharsets(m_charsets);
	}
}

void CharsetEditorFrame::InitMenu(wxMenuBar& menu, ImageList& /*ilist*/) const
{
	ClearMenu(menu);
	const int file = menu.FindMenu("File");
	if (file == wxNOT_FOUND) return;
	auto& fileMenu = *menu.GetMenu(file);
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_YML, "Export Character Set as YAML...");
	AddMenuItem(fileMenu, 1, ID_FILE_IMPORT_YML, "Import Character Set from YAML...");

}

void CharsetEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	switch (evt.GetId())
	{
	case ID_FILE_EXPORT_YML:
		OnExportYml();
		break;
	case ID_FILE_IMPORT_YML:
		OnImportYml();
		break;
	}
	UpdateUI();
}

void CharsetEditorFrame::OnExportYml()
{
	if (!m_gd || !m_gd->GetStringData())
	{
		return;
	}
	CommitPendingEdits();
	// Offer the name the loader looks for, so an export dropped into a disassembly's
	// metadata directory is picked up without renaming.
	const wxString default_file = wxString::Format("charset_%s.yaml",
		wxString::FromUTF8(Landstalker::Charset::GetCharsetYamlName(m_gd->GetStringData()->GetRegion())));
	wxFileDialog fd(this, _("Export Character Set as YAML"), "", default_file,
		"YAML file (*.yml, *.yaml)|*.yml;*.yaml|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() == wxID_CANCEL)
	{
		return;
	}
	if (!Landstalker::Charset::SaveCharsetsToYaml(NativePath(fd.GetPath()), m_charsets))
	{
		wxMessageBox("Failed to write \"" + fd.GetPath() + "\".", "Export Character Set",
			wxOK | wxICON_ERROR, this);
	}
}

void CharsetEditorFrame::OnImportYml()
{
	if (!m_gd || !m_gd->GetStringData())
	{
		return;
	}
	CommitPendingEdits();
	wxFileDialog fd(this, _("Import Character Set from YAML"), "", "",
		"YAML Files (*.yml, *.yaml)|*.yml;*.yaml|All Files (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() == wxID_CANCEL)
	{
		return;
	}
	if (!Landstalker::Charset::LoadCharsetsFromYaml(NativePath(fd.GetPath()), m_charsets))
	{
		wxMessageBox("Could not parse \"" + fd.GetPath() + "\" as a character set YAML file.",
			"Import Character Set", wxOK | wxICON_ERROR, this);
		return;
	}
	Populate();
	ApplyToGameData();
}
