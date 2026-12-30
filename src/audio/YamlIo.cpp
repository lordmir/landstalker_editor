#include <audio/YamlIo.h>

#include <fstream>
#include <sstream>
#include <stdexcept>

#include <wx/dirdlg.h>
#include <wx/utils.h>
#include <wx/filedlg.h>
#include <wx/msgdlg.h>
#include <wx/window.h>

std::filesystem::path AudioFilePath(const wxString& path)
{
	if (path.empty()) throw std::runtime_error("No path selected.");
#ifdef _WIN32
	return path.ToStdWstring();
#else
	return path.ToStdString(wxConvUTF8);
#endif
}

namespace
{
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
	try
	{
		YAML::Emitter out;
		emit(out);
		if (!out.good()) throw std::runtime_error("Failed to build the YAML document.");
		std::ofstream ofs(AudioFilePath(fd.GetPath()));
		ofs << out.c_str();
		ofs.close();
		if (!ofs) throw std::runtime_error("Unable to write to the selected file.");
		return true;
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, parent);
		return false;
	}
}

bool ImportYamlWithDialog(wxWindow* parent, const wxString& title,
	const std::function<void(const YAML::Node&)>& apply)
{
	wxFileDialog fd(parent, title, "", "", YAML_WILDCARD, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
	if (fd.ShowModal() == wxID_CANCEL)
	{
		return false;
	}
	try
	{
		std::ifstream ifs(AudioFilePath(fd.GetPath()), std::ios::binary);
		std::ostringstream contents;
		contents << ifs.rdbuf();
		if (!ifs || !contents) throw std::runtime_error("Unable to read the selected file.");
		apply(YAML::Load(contents.str()));
		return true;
	}
	catch (const std::exception& e)
	{
		wxMessageBox(wxString("Unable to import YAML.\n") + wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, parent);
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
		const auto directory = AudioFilePath(dialog.GetPath());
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
		AudioPoolYaml::Import(data, kind, AudioFilePath(dialog.GetPath()));
		return true;
	}
	catch (const std::exception& e)
	{
		wxMessageBox("Nothing imported.\n" + wxString::FromUTF8(e.what()), title, wxOK | wxICON_ERROR, parent);
		return false;
	}
}
