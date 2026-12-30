#include <script/CharacterSfxYaml.h>
#include <audio/YamlIo.h>
#include <fstream>
#include <script/CharacterSfxFrame.h>

enum MENU_IDS
{
	ID_FILE_EXPORT_YML = 20000,
	ID_FILE_IMPORT_YML
};

CharacterSfxEditorFrame::CharacterSfxEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	auto* layout = new wxBoxSizer(wxVERTICAL);
	m_editor = new CharacterSfxEditorCtrl(this);
	layout->Add(m_editor, 1, wxEXPAND);
	SetSizer(layout);
}

bool CharacterSfxEditorFrame::Open(int chr)
{
	if (m_gd)
	{
		m_editor->Open(chr);
		return true;
	}
	return false;
}

void CharacterSfxEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd && gd->GetStringData() ? gd : nullptr;
	m_editor->SetGameData(m_gd);
}

void CharacterSfxEditorFrame::ClearGameData()
{
	m_editor->ClearGameData();
	m_gd.reset();
}

void CharacterSfxEditorFrame::InitMenu(wxMenuBar& menu, ImageList& /*ilist*/) const
{
	ClearMenu(menu);
	const int file = menu.FindMenu("File");
	if (file == wxNOT_FOUND) return;
	auto& fileMenu = *menu.GetMenu(file);
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_YML, "Export Sound Effects as YAML...");
	AddMenuItem(fileMenu, 1, ID_FILE_IMPORT_YML, "Import Sound Effects from YAML...");
}

void CharacterSfxEditorFrame::OnMenuClick(wxMenuEvent& evt)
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
}

void CharacterSfxEditorFrame::OnExportYml()
{
	if (!m_gd) return;
	wxFileDialog fd(this, _("Export Character Sounds as YAML"), "", "char_sfx.yaml",
		"YAML file (*.yaml, *.yml)|*.yaml;*.yml|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_OK) return;
	try
	{
		const auto yaml = m_gd->GetStringData()->ExportSpecialCharTalkSfxYaml();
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

void CharacterSfxEditorFrame::OnImportYml()
{
	if (!m_gd) return;
	if (ImportYamlWithDialog(this, _("Import Character Sounds from YAML"), [&](const YAML::Node& root)
	{
		ApplyCharacterSfxYaml(root, *m_gd->GetStringData());
	}))
	{
		m_editor->RefreshData();
	}
}
