#ifndef _YAML_IO_H_
#define _YAML_IO_H_

#include <audio/AudioPoolYaml.h>
#include <functional>
#include <string>

#include <wx/string.h>
#include <yaml-cpp/yaml.h>

class wxWindow;

std::filesystem::path AudioFilePath(const wxString& path);

// The file-dialog + read/write + error-reporting boilerplate shared by every audio editor's
// "Export ... as YAML" / "Import ... from YAML" menu action. The emit callback streams the
// document; the apply callback parses it (throwing std::runtime_error / YAML::Exception on bad
// input, which is reported to the user as a message box). Both return false when the user
// cancelled or something failed - callers only need to refresh their UI on a successful import.
bool ExportYamlWithDialog(wxWindow* parent, const wxString& title, const wxString& default_filename,
    const std::function<void(YAML::Emitter&)>& emit);
bool ImportYamlWithDialog(wxWindow* parent, const wxString& title,
    const std::function<void(const YAML::Node&)>& apply);

void ExportPoolWithDialog(wxWindow* parent, const Landstalker::MusicData& data, AudioPoolYaml::Kind kind);
bool ImportPoolWithDialog(wxWindow* parent, Landstalker::MusicData& data, AudioPoolYaml::Kind kind);

#endif // _YAML_IO_H_
