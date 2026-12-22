#include <audio/YamlIo.h>

#include <fstream>
#include <sstream>
#include <stdexcept>

#include <wx/dirdlg.h>
#include <wx/utils.h>
#include <wx/filedlg.h>
#include <wx/msgdlg.h>
#include <wx/window.h>

namespace
{
	std::filesystem::path DirectoryPath(const wxDirDialog& dialog)
	{
		if (dialog.GetPath().empty()) throw std::runtime_error("No folder selected.");
#ifdef _WIN32
		return dialog.GetPath().ToStdWstring();
#else
		return dialog.GetPath().ToStdString(wxConvUTF8);
#endif
	}

	constexpr const char* YAML_WILDCARD = "YAML file (*.yml;*.yaml)|*.yml;*.yaml|All Files (*.*)|*.*";
}

bool ExportYamlWithDialog(wxWindow* parent, const wxString& title, const wxString& default_filename,
	const std::function<void(YAML::Emitter&)>& emit)
{
	wxFileDialog fd(parent, title, "", default_filename, YAML_WILDCARD, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
	if (fd.ShowModal() == wxID_CANCEL)
	{
		return false;
	}
	YAML::Emitter out;
	emit(out);
	if (!out.good())
	{
		wxMessageBox("Failed to build the YAML document.", title, wxOK | wxICON_ERROR, parent);
		return false;
	}
	std::ofstream ofs(fd.GetPath().ToStdString());
	if (!ofs.is_open())
	{
		wxMessageBox("Unable to write to the selected file.", title, wxOK | wxICON_ERROR, parent);
		return false;
	}
	ofs << out.c_str();
	return true;
}

bool ImportYamlWithDialog(wxWindow* parent, const wxString& title,
	const std::function<void(const YAML::Node&)>& apply)
{
	wxFileDialog fd(parent, title, "", "", YAML_WILDCARD, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() == wxID_CANCEL)
	{
		return false;
	}
	std::ifstream ifs(fd.GetPath().ToStdString(), std::ios::binary);
	if (!ifs.is_open())
	{
		wxMessageBox("Unable to read the selected file.", title, wxOK | wxICON_ERROR, parent);
		return false;
	}
	std::ostringstream contents;
	contents << ifs.rdbuf();
	try
	{
		apply(YAML::Load(contents.str()));
		return true;
	}
	catch (const std::exception& e)
	{
		wxMessageBox(std::string("Error when parsing YAML:\n") + e.what(), title, wxOK | wxICON_ERROR, parent);
		return false;
	}
}

void ExportPoolWithDialog(wxWindow* parent, const Landstalker::MusicData& data, AudioPoolYaml::Kind kind)
{
	const wxString title = kind == AudioPoolYaml::Kind::Music ? "Export All Music as YAML" : "Export All SFX as YAML";
	wxDirDialog dialog(parent, title);
	if (dialog.ShowModal() != wxID_OK) return;
	try
	{
		const auto directory = DirectoryPath(dialog);
		const auto names = AudioPoolYaml::FileNames(data, kind);
		int existing = 0;
		for (const auto& name : names)
			if (std::filesystem::exists(directory / name)) ++existing;
		if (existing && wxMessageBox(wxString::Format("Overwrite %d existing YAML file(s)?", existing),
			title, wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, parent) != wxYES) return;
		wxBusyCursor busy;
		AudioPoolYaml::Export(data, kind, directory);
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, parent);
	}
}

bool ImportPoolWithDialog(wxWindow* parent, Landstalker::MusicData& data, AudioPoolYaml::Kind kind)
{
	const bool music = kind == AudioPoolYaml::Kind::Music;
	const wxString title = music ? "Import All Music from YAML" : "Import All SFX from YAML";
	wxDirDialog dialog(parent, title, wxEmptyString, wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
	if (dialog.ShowModal() != wxID_OK) return false;
	const auto prompt = music ? "Replace all music tracks from this folder?" : "Replace all sound effects from this folder?";
	if (wxMessageBox(prompt, title, wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, parent) != wxYES) return false;
	try
	{
		wxBusyCursor busy;
		AudioPoolYaml::Import(data, kind, DirectoryPath(dialog));
		return true;
	}
	catch (const std::exception& e)
	{
		wxMessageBox("Nothing imported.\n" + wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, parent);
		return false;
	}
}
