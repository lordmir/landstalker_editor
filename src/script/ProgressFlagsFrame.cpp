#include <script/ProgressFlagsFrame.h>
#include <audio/YamlIo.h>
#include <fstream>

enum MENU_IDS
{
	ID_FILE_EXPORT_YML = 20000,
	ID_FILE_IMPORT_YML
};

ProgressFlagsEditorFrame::ProgressFlagsEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	auto* layout = new wxBoxSizer(wxVERTICAL);
	m_editor = new ProgressFlagsEditorCtrl(this);
	layout->Add(m_editor, 1, wxEXPAND);
	SetSizer(layout);
}

bool ProgressFlagsEditorFrame::Open(int quest, int row)
{
	if (!m_gd) return false;
	try
	{
		m_editor->Open(quest, row);
		return true;
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), _("Cannot open progress flags"), wxOK | wxICON_ERROR, this);
		return false;
	}
}

void ProgressFlagsEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd && gd->GetScriptData() && gd->GetScriptData()->HasTables() &&
		gd->GetScriptData()->GetProgressFlagsFuncs() ? gd : nullptr;
	m_editor->SetGameData(m_gd);
}

void ProgressFlagsEditorFrame::ClearGameData()
{
	m_editor->ClearGameData();
	m_gd.reset();
}

void ProgressFlagsEditorFrame::CommitPendingEdits()
{
	m_editor->CommitPendingEdits();
}

void ProgressFlagsEditorFrame::InitProperties(wxPropertyGridManager& props) const
{
	if (props.GetGrid()) props.GetGrid()->Clear();
	EditorFrame::InitProperties(props);
}

void ProgressFlagsEditorFrame::InitMenu(wxMenuBar& menu, ImageList& /*ilist*/) const
{
	ClearMenu(menu);
	const int file = menu.FindMenu("File");
	if (file == wxNOT_FOUND) return;
	auto& fileMenu = *menu.GetMenu(file);
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_YML, "Export Flag Mapping as YAML...");
	AddMenuItem(fileMenu, 1, ID_FILE_IMPORT_YML, "Import Flag Mapping from YAML...");
}

void ProgressFlagsEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	switch (evt.GetId())
	{
	case ID_FILE_EXPORT_YML: OnExportYml(); break;
	case ID_FILE_IMPORT_YML: OnImportYml(); break;
	default: evt.Skip(); break;
	}
}

void ProgressFlagsEditorFrame::OnExportYml()
{
	if (!m_gd) return;
	CommitPendingEdits();
	wxFileDialog fd(this, _("Export Flags as YAML"), "", "progress_flags.yaml",
		"YAML file (*.yaml, *.yml)|*.yaml;*.yml|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_OK) return;
	try
	{
		const auto yaml = Landstalker::ProgressFlags::ToYaml(*m_gd->GetScriptData()->GetProgressFlagsFuncs());
		std::ofstream file;
		file.exceptions(std::ios::failbit | std::ios::badbit);
		file.open(AudioFilePath(fd.GetPath()), std::ios::binary);
		file << yaml;
		file.close();
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), fd.GetTitle(), wxOK | wxICON_ERROR, this);
	}
}

void ProgressFlagsEditorFrame::OnImportYml()
{
	if (!m_gd) return;
	CommitPendingEdits();
	wxFileDialog fd(this, _("Import Flags from YAML"), "", "",
		"YAML files (*.yml, *.yaml)|*.yml;*.yaml|All Files (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() != wxID_OK) return;
	try
	{
		std::ifstream file(AudioFilePath(fd.GetPath()), std::ios::binary);
		if (!file) throw std::runtime_error("Could not open the selected file.");
		std::ostringstream yaml;
		yaml << file.rdbuf();
		if (!yaml || file.bad()) throw std::runtime_error("Could not read the selected file or it is empty.");
		m_editor->ImportYaml(yaml.str());
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), fd.GetTitle(), wxOK | wxICON_ERROR, this);
	}
}
