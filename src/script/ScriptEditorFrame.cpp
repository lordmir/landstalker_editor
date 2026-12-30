#include <script/ScriptEditorFrame.h>

#include <audio/YamlIo.h>
#include <landstalker/misc/Utils.h>
#include <fstream>

enum MENU_IDS
{
	ID_FILE_EXPORT_YML = 20000,
	ID_FILE_IMPORT_YML,
	ID_FILE_EXPORT_BINARY,
	ID_FILE_IMPORT_BINARY
};

ScriptEditorFrame::ScriptEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	auto* layout = new wxBoxSizer(wxVERTICAL);
	m_editor = new ScriptEditorCtrl(this);
	layout->Add(m_editor, 1, wxEXPAND);
	SetSizer(layout);
}

void ScriptEditorFrame::CommitPendingEdits()
{
	m_editor->CommitPendingEdits();
}

bool ScriptEditorFrame::Open(int row)
{
	if (m_gd)
	{
		m_editor->Open(row);
		return true;
	}
	return false;
}

void ScriptEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd && gd->GetStringData() && gd->GetScriptData() && gd->GetScriptData()->GetScript() ? gd : nullptr;
	m_editor->SetGameData(m_gd);
}

void ScriptEditorFrame::ClearGameData()
{
	m_editor->ClearGameData();
	m_gd.reset();
}

void ScriptEditorFrame::InitProperties(wxPropertyGridManager& props) const
{
	if (props.GetGrid()) props.GetGrid()->Clear();
	EditorFrame::InitProperties(props);
}

void ScriptEditorFrame::InitMenu(wxMenuBar& menu, ImageList& /*ilist*/) const
{
	// No frame-level toolbar - ScriptEditorCtrl's own embedded Append/Insert/Delete/Move Up/Down
	// buttons already cover these actions directly on the dataview they act on.
	ClearMenu(menu);
	const int file = menu.FindMenu("File");
	if (file == wxNOT_FOUND) return;
	auto& fileMenu = *menu.GetMenu(file);
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_YML, "Export Script as YAML...");
	AddMenuItem(fileMenu, 1, ID_FILE_IMPORT_YML, "Import Script from YAML...");
	AddMenuItem(fileMenu, 2, ID_FILE_EXPORT_BINARY, "Export Script as Binary...");
	AddMenuItem(fileMenu, 3, ID_FILE_IMPORT_BINARY, "Import Script from Binary...");
}

void ScriptEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	switch (evt.GetId())
	{
	case ID_FILE_EXPORT_YML: TransferScript(false, false); break;
	case ID_FILE_IMPORT_YML: TransferScript(true, false); break;
	case ID_FILE_EXPORT_BINARY: TransferScript(false, true); break;
	case ID_FILE_IMPORT_BINARY: TransferScript(true, true); break;
	default: evt.Skip(); break;
	}
}

void ScriptEditorFrame::TransferScript(bool importing, bool binary)
{
	if (!m_gd) return;
	CommitPendingEdits();
	const wxString title = importing
		? (binary ? _("Import Script from Binary") : _("Import Script from YAML"))
		: (binary ? _("Export Script as Binary") : _("Export Script as YAML"));
	const wxString filter = binary ? "Binary files (*.bin)|*.bin|All Files (*.*)|*.*"
		: "YAML files (*.yaml, *.yml)|*.yaml;*.yml|All Files (*.*)|*.*";
	wxFileDialog fd(this, title, "", binary ? "script.bin" : "script.yaml", filter,
		importing ? wxFD_OPEN | wxFD_FILE_MUST_EXIST : wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() != wxID_OK) return;
	try
	{
		const auto path = AudioFilePath(fd.GetPath());
		const auto script = m_gd->GetScriptData()->GetScript();
		if (importing)
		{
			std::ifstream file;
			file.exceptions(std::ios::failbit | std::ios::badbit);
			file.open(path, std::ios::binary | std::ios::ate);
			const auto size = static_cast<std::streamoff>(file.tellg());
			if (size <= 0) throw std::runtime_error("The script file is empty.");
			if (binary && (size % 2 || size > 131072))
				throw std::runtime_error("Expected 1 to 65536 complete 16-bit script entries.");
			file.seekg(0);
			if (binary)
			{
				std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
				file.read(reinterpret_cast<char*>(bytes.data()), size);
				*script = Landstalker::Script(bytes);
			}
			else
			{
				std::string yaml(static_cast<std::size_t>(size), 0);
				file.read(yaml.data(), size);
				script->FromYaml(m_gd, yaml);
			}
			m_editor->RefreshData();
		}
		else
		{
			// Finish conversion before opening the destination for truncation.
			std::string output;
			if (binary)
			{
				const auto bytes = script->ToBytes();
				output.assign(bytes.begin(), bytes.end());
			}
			else output = Landstalker::wstr_to_utf8(script->ToYaml(m_gd));
			std::ofstream file;
			file.exceptions(std::ios::failbit | std::ios::badbit);
			file.open(path, std::ios::binary);
			file.write(output.data(), output.size());
			file.close();
		}
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, this);
	}
}
