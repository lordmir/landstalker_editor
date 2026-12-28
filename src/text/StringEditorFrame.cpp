#include <text/StringEditorFrame.h>
#include <misc/DataViewModelAssociate.h>
#include <wx/dataview.h>
#include <text/StringTableIO.h>
#include <wx/file.h>
#include <algorithm>
#include <fstream>
#include <sstream>

enum MENU_IDS
{
    ID_FILE_EXPORT = 22000,
    ID_FILE_IMPORT
};

static const std::string MODE_DESCRIPTORS[] =
{
    "Main",
    "Intro",
    "Character Name",
    "Special Character Name",
    "Default Character Name",
    "Item Name",
    "Menu",
    "End Credit",
    "System"
};


static std::filesystem::path DialogPath(const wxFileDialog& dialog)
{
#ifdef _WIN32
    return dialog.GetPath().ToStdWstring();
#else
    return dialog.GetPath().utf8_string();
#endif
}

wxBEGIN_EVENT_TABLE(StringEditorFrame, EditorFrame)
EVT_DATAVIEW_SELECTION_CHANGED(wxID_ANY, StringEditorFrame::OnSelectionChange)
wxEND_EVENT_TABLE()

StringEditorFrame::StringEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst),
      m_type(Landstalker::StringData::Type::MAIN),
      m_stringView(nullptr),
      m_model(nullptr)
{
	m_mgr.SetManagedWindow(this);

	// No frame-level toolbar - embedded buttons here cover Append/Insert/Delete/Move Up/Down
	// directly, so m_stringView needs a wrapping panel (rather than being the AUI center pane
	// itself) to have somewhere to put them.
	wxPanel* content_panel = new wxPanel(this, wxID_ANY);
	wxBoxSizer* vsizer = new wxBoxSizer(wxVERTICAL);
	content_panel->SetSizer(vsizer);

	wxBoxSizer* button_sizer = new wxBoxSizer(wxHORIZONTAL);
	m_append_button = new wxButton(content_panel, wxID_ANY, "Append");
	m_insert_button = new wxButton(content_panel, wxID_ANY, "Insert");
	m_delete_button = new wxButton(content_panel, wxID_ANY, "Delete");
	m_move_up_button = new wxButton(content_panel, wxID_ANY, "Move Up");
	m_move_down_button = new wxButton(content_panel, wxID_ANY, "Move Down");
	m_append_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnAppend(); });
	m_insert_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnInsert(); });
	m_delete_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnDelete(); });
	m_move_up_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMoveUp(); });
	m_move_down_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMoveDown(); });
	button_sizer->Add(m_append_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_insert_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_delete_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_move_up_button, 0, wxRIGHT, 4);
	button_sizer->Add(m_move_down_button, 0);
	vsizer->Add(button_sizer, 0, wxALL, 4);

	m_stringView = new wxDataViewCtrl(content_panel, wxID_ANY);
	vsizer->Add(m_stringView, 1, wxALL | wxEXPAND, 5);

	m_mgr.AddPane(content_panel, wxAuiPaneInfo().CenterPane());

	// tell the manager to "commit" all the changes just made
	m_mgr.Update();
	UpdateUI();
}

StringEditorFrame::~StringEditorFrame()
{
    m_mgr.UnInit();
}

void StringEditorFrame::GoToIntroString(int index)
{
	SetMode(Landstalker::StringData::Type::INTRO);
    if (index >= 0) SelectRow(index);
}

void StringEditorFrame::SetMode(Landstalker::StringData::Type type)
{
    auto data = m_gd ? m_gd->GetStringData() : nullptr;
    if (!data || static_cast<size_t>(type) >= std::size(MODE_DESCRIPTORS)) return;

    m_model = nullptr;
    m_stringView->ClearColumns();
    m_type = type;
    auto model = new StringDataViewModel(type, data);
    AssociateDataViewModel(m_stringView, model);
    m_model = model;
    model->DecRef();
    auto font = m_stringView->GetFont();
    if (type != Landstalker::StringData::Type::MAIN)
    {
        font.SetFamily(wxFONTFAMILY_TELETYPE);
    }
    else
    {
        font.SetFamily(wxFONTFAMILY_DEFAULT);
    }
    m_stringView->SetFont(font);
    m_stringView->InsertColumn(0, new wxDataViewColumn(m_model->GetColumnHeader(0),
        new wxDataViewTextRenderer("long"), 0, 50, wxALIGN_RIGHT));
    if (type == Landstalker::StringData::Type::INTRO)
    {
        m_stringView->InsertColumn(1, new wxDataViewColumn(m_model->GetColumnHeader(1),
            new wxDataViewSpinRenderer(0, 65535, wxDATAVIEW_CELL_EDITABLE), 1, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(2, new wxDataViewColumn(m_model->GetColumnHeader(2),
            new wxDataViewSpinRenderer(0, 65535, wxDATAVIEW_CELL_EDITABLE), 2, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(3, new wxDataViewColumn(m_model->GetColumnHeader(3),
            new wxDataViewSpinRenderer(0, 65535, wxDATAVIEW_CELL_EDITABLE), 3, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(4, new wxDataViewColumn(m_model->GetColumnHeader(4),
            new wxDataViewSpinRenderer(0, 65535, wxDATAVIEW_CELL_EDITABLE), 4, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(5, new wxDataViewColumn(m_model->GetColumnHeader(5),
            new wxDataViewSpinRenderer(0, 65535, wxDATAVIEW_CELL_EDITABLE), 5, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(6, new wxDataViewColumn(m_model->GetColumnHeader(6),
            new wxDataViewTextRenderer("string", wxDATAVIEW_CELL_EDITABLE), 6, 160, wxALIGN_LEFT));
        m_stringView->InsertColumn(7, new wxDataViewColumn(m_model->GetColumnHeader(7),
            new wxDataViewTextRenderer("string", wxDATAVIEW_CELL_EDITABLE), 7, -1, wxALIGN_LEFT));
    }
    else if (type == Landstalker::StringData::Type::END_CREDITS)
    {
        m_stringView->InsertColumn(1, new wxDataViewColumn(m_model->GetColumnHeader(1),
            new wxDataViewSpinRenderer(-128, 127, wxDATAVIEW_CELL_EDITABLE), 1, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(2, new wxDataViewColumn(m_model->GetColumnHeader(2),
            new wxDataViewSpinRenderer(-128, 127, wxDATAVIEW_CELL_EDITABLE), 2, 80, wxALIGN_CENTER));
        m_stringView->InsertColumn(3, new wxDataViewColumn(m_model->GetColumnHeader(3),
            new wxDataViewTextRenderer("string", wxDATAVIEW_CELL_EDITABLE), 3, -1, wxALIGN_LEFT));
    }
    else
    {
        m_stringView->InsertColumn(1, new wxDataViewColumn(m_model->GetColumnHeader(1),
            new wxDataViewTextRenderer("string", wxDATAVIEW_CELL_EDITABLE), 1, -1, wxALIGN_LEFT));
    }
    m_stringView->UnselectAll();
    UpdateUI();
	Update();
}

void StringEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
    if (!m_model) return;
    const auto id = evt.GetId();
    switch (id)
    {
    case ID_FILE_EXPORT:
        OnMenuExport();
        break;
    case ID_FILE_IMPORT:
        OnMenuImport();
        break;
    default:
        return;
    }
    UpdateUI();
}

void StringEditorFrame::OnMenuImport()
{
    std::string title = "Import " + MODE_DESCRIPTORS[static_cast<int>(m_type)] + " Strings";
    std::string filter = "Text File (*.txt)|*.txt|All Files (*.*)|*.*";
    if (m_type == Landstalker::StringData::Type::INTRO || m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        filter = "Tab-separated text (*.csv)|*.csv|All Files (*.*)|*.*";
    }
    wxFileDialog fd(this, title, "", "", filter,
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (fd.ShowModal() == wxID_OK)
    {
        const auto path = DialogPath(fd);
        ImportStrings(path, m_type);
    }
}

void StringEditorFrame::OnMenuExport()
{
    std::string title = "Export " + MODE_DESCRIPTORS[static_cast<int>(m_type)] + " Strings";
    std::string filter = "Text File (*.txt)|*.txt|All Files (*.*)|*.*";
    if (m_type == Landstalker::StringData::Type::INTRO || m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        filter = "Tab-separated text (*.csv)|*.csv|All Files (*.*)|*.*";
    }
    wxFileDialog fd(this, title, "", "", filter,
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (fd.ShowModal() == wxID_OK)
    {
        const auto path = DialogPath(fd);
        ExportStrings(path, m_type);
    }
}

int StringEditorFrame::SelectedRow() const
{
    if (!m_model) return -1;
    const auto item = m_stringView->GetSelection();
    if (!item.IsOk()) return -1;
    const auto row = m_model->GetRow(item);
    return row < m_model->GetRowCount() ? static_cast<int>(row) : -1;
}

void StringEditorFrame::SelectRow(unsigned int row)
{
    if (!m_model || row >= m_model->GetRowCount()) return;
    const auto item = m_model->GetItem(row);
    m_stringView->SetCurrentItem(item);
    m_stringView->Select(item);
    m_stringView->EnsureVisible(item);
    UpdateUI();
}

void StringEditorFrame::OnAppend()
{
    if (!IsAddRemoveAllowed()) return;
    const auto row = m_model->GetRowCount();
    if (m_model->AddRow(row)) SelectRow(row);
}

void StringEditorFrame::OnInsert()
{
    if (!IsAddRemoveAllowed()) return;
    const auto row = std::max(0, SelectedRow());
    if (m_model->AddRow(row)) SelectRow(row);
}

void StringEditorFrame::OnDelete()
{
    const int row = SelectedRow();
    if (row < 0 || !IsAddRemoveAllowed() || !m_model->DeleteRow(row)) return;
    const auto count = m_model->GetRowCount();
    if (count) SelectRow(std::min(static_cast<unsigned int>(row), count - 1));
    else UpdateUI();
}

void StringEditorFrame::OnMoveUp()
{
    const int row = SelectedRow();
    if (row > 0 && m_model->SwapRows(row, row - 1)) SelectRow(row - 1);
}

void StringEditorFrame::OnMoveDown()
{
    const int row = SelectedRow();
    if (row >= 0 && m_model->SwapRows(row, row + 1)) SelectRow(row + 1);
}

bool StringEditorFrame::IsAddRemoveAllowed() const
{
    return m_model && m_model->CanResize();
}

void StringEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
    ClearGameData();
    m_gd = gd;
    SetMode(Landstalker::StringData::Type::MAIN);
}

void StringEditorFrame::ClearGameData()
{
    m_model = nullptr;
    m_stringView->ClearColumns();
    AssociateDataViewModel(m_stringView, nullptr);
    m_gd.reset();
    m_type = Landstalker::StringData::Type::MAIN;
    UpdateUI();
}

bool StringEditorFrame::ExportStrings(const std::filesystem::path& filename, Landstalker::StringData::Type mode)
{
    auto data = m_gd ? m_gd->GetStringData() : nullptr;
    if (!data || static_cast<size_t>(mode) >= std::size(MODE_DESCRIPTORS)) return false;
    try
    {
        std::ostringstream output;
        StringTableIO::Write(output, *data, mode);
        const auto bytes = output.str();
#ifdef _WIN32
        wxTempFile file(filename.wstring());
#else
        wxTempFile file(wxString::FromUTF8(filename.native()));
#endif
        if (!file.IsOpened() || !file.Write(bytes.data(), bytes.size()) || !file.Commit())
            throw std::runtime_error("Could not save the string table.");
        return true;
    }
    catch (const std::exception& e)
    {
        wxMessageBox(wxString::FromUTF8(e.what()), "String export failed", wxOK | wxICON_ERROR, this);
        return false;
    }
}

bool StringEditorFrame::ImportStrings(const std::filesystem::path& filename, Landstalker::StringData::Type mode)
{
    auto data = m_gd ? m_gd->GetStringData() : nullptr;
    if (!data || static_cast<size_t>(mode) >= std::size(MODE_DESCRIPTORS)) return false;
    try
    {
        std::ifstream input(filename, std::ios::binary);
        if (!input) throw std::runtime_error("Could not open the string table.");
        StringTableIO::Read(input, *data, mode);
        if (m_model && mode == m_type) m_model->Reset(m_model->GetRowCount());
        UpdateUI();
        return true;
    }
    catch (const std::exception& e)
    {
        wxMessageBox(wxString::FromUTF8(e.what()), "String import failed", wxOK | wxICON_ERROR, this);
        return false;
    }
}

void StringEditorFrame::UpdateUI() const
{
    const int row = SelectedRow();
    m_append_button->Enable(IsAddRemoveAllowed());
    m_insert_button->Enable(IsAddRemoveAllowed());
    m_delete_button->Enable(row >= 0 && IsAddRemoveAllowed());
    m_move_up_button->Enable(row > 0);
    m_move_down_button->Enable(row >= 0 && static_cast<unsigned int>(row + 1) < m_model->GetRowCount());
}

void StringEditorFrame::OnSelectionChange(wxDataViewEvent& evt)
{
    UpdateUI();
    evt.Skip();
}

void StringEditorFrame::InitMenu(wxMenuBar& menu, ImageList& /*ilist*/) const
{
    // No frame-level toolbar - the embedded Append/Insert/Delete/Move Up/Down buttons next to
    // m_stringView already cover these actions directly.
    ClearMenu(menu);
    auto& fileMenu = *menu.GetMenu(menu.FindMenu("File"));
    AddMenuItem(fileMenu, 0, ID_FILE_EXPORT, "Export Strings...");
    AddMenuItem(fileMenu, 1, ID_FILE_IMPORT, "Import Strings...");

    UpdateUI();
    m_mgr.Update();
}
