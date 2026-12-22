#include <behaviours/BehaviourScriptEditorFrame.h>
#include <landstalker/behaviours/BehaviourYamlConverter.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <wx/wx.h>
#include <wx/textdlg.h>
#include <wx/hyperlink.h>
#include <landstalker/misc/Labels.h>

using namespace Landstalker;

enum MENU_IDS
{
	ID_FILE_EXPORT_YML = 20000,
	ID_FILE_EXPORT_ALL_YML,
	ID_FILE_IMPORT_YML,
	ID_FILE_IMPORT_ALL_YML
};

BehaviourScriptEditorFrame::BehaviourScriptEditorFrame(wxWindow* parent, ImageList* imglst)
	: EditorFrame(parent, wxID_ANY, imglst)
{
	m_mgr.SetManagedWindow(this);
	m_editor = new BehaviourScriptEditorCtrl(this);

	// Left pane: the behaviour script list - same layout as the entity editor's entity list.
	wxPanel* left = new wxPanel(this, wxID_ANY);
	wxBoxSizer* lv = new wxBoxSizer(wxVERTICAL);
	m_script_list = new wxListBox(left, wxID_ANY, wxDefaultPosition, wxDefaultSize, 0, nullptr, wxLB_SINGLE);
	m_script_list->SetToolTip("Behaviour scripts in id order.");
	lv->Add(m_script_list, 1, wxEXPAND | wxALL, 3);
	m_rename = new wxButton(left, wxID_ANY, "Rename...");
	lv->Add(m_rename, 0, wxEXPAND | wxALL, 3);
	left->SetSizer(lv);
	m_script_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { OnScriptSelected(); });
	m_rename->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnRenameScript(); });

	// Bottom pane: the "Used By" list - a scrolled panel of clickable room hyperlinks, rebuilt
	// per script (see RefreshUsage()).
	m_usage_pane = new wxScrolledWindow(this, wxID_ANY);
	m_usage_pane->SetScrollRate(0, 8);
	m_usage_pane->SetSizer(new wxBoxSizer(wxVERTICAL));

	// add the panes to the manager
	m_mgr.SetDockSizeConstraint(0.5, 0.5);
	m_mgr.AddPane(left, wxAuiPaneInfo().Left().Caption("Scripts").MinSize(wxSize(200, -1))
		.BestSize(wxSize(240, -1)).CloseButton(false).Floatable(false).Resizable());
	m_mgr.AddPane(m_usage_pane, wxAuiPaneInfo().Bottom().Caption("Used By").MinSize(wxSize(-1, 80))
		.BestSize(wxSize(-1, 120)).CloseButton(false).Floatable(false).Resizable());
	m_mgr.AddPane(m_editor, wxAuiPaneInfo().CenterPane());

	// tell the manager to "commit" all the changes just made
	m_mgr.Update();
}

BehaviourScriptEditorFrame::~BehaviourScriptEditorFrame()
{
}

bool BehaviourScriptEditorFrame::Open(int script_id)
{
	if (m_gd && script_id >= 0)
	{
		m_script_id = script_id;
		m_editor->Open(m_script_id);
		SelectScriptInList(script_id);
		RefreshUsage();
		Update();
		return true;
	}
	return false;
}

void BehaviourScriptEditorFrame::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	m_gd = gd;
	m_editor->SetGameData(gd);
	RefreshScriptList();
	RefreshUsage();
}

void BehaviourScriptEditorFrame::ClearGameData()
{
	m_script_id = -1;
	m_editor->ClearGameData();
	m_gd.reset();
	RefreshScriptList();
	RefreshUsage();
	m_reset_props = true;
	FireEvent(EVT_PROPERTIES_UPDATE);
}

bool BehaviourScriptEditorFrame::Show(bool show)
{
	if (show)
	{
		// See the header comment: names can change while this editor is hidden.
		RefreshScriptList();
	}
	return EditorFrame::Show(show);
}

void BehaviourScriptEditorFrame::RefreshScriptList()
{
	m_script_list->Freeze();
	m_script_list->Clear();
	m_script_ids.clear();
	wxString tooltip = "Behaviour scripts in id order.";
	if (m_gd)
	{
		for (const auto& script : m_gd->GetSpriteData()->GetScriptNames())
		{
			m_script_ids.push_back(script.first);
			m_script_list->Append(StrWPrintf(L"[%03d] %ls", script.first,
				SpriteData::GetBehaviourDisplayName(script.first).c_str()));
		}
		if (const auto& unread = m_gd->GetSpriteData()->GetScriptsError(); !unread.empty())
		{
			// SpriteData loaded none (the editor pane says why, in full): a row that opens nothing.
			m_script_list->Append("(The behaviour tables couldn't be read)");
			tooltip = "The behaviour scripts couldn't be read: " + wxString::FromUTF8(unread);
		}
	}
	m_script_list->SetToolTip(tooltip);
	m_script_list->Enable(m_gd != nullptr);
	m_rename->Enable(m_gd != nullptr && !m_script_ids.empty());
	m_script_list->Thaw();
	SelectScriptInList(GetOpenScriptId());
}

void BehaviourScriptEditorFrame::SelectScriptInList(int script_id)
{
	const auto it = std::find(m_script_ids.cbegin(), m_script_ids.cend(), script_id);
	if (it != m_script_ids.cend())
	{
		const int row = static_cast<int>(std::distance(m_script_ids.cbegin(), it));
		if (m_script_list->GetSelection() != row)
		{
			m_script_list->SetSelection(row);
			m_script_list->EnsureVisible(row);
		}
	}
	else
	{
		m_script_list->SetSelection(wxNOT_FOUND);
	}
}

void BehaviourScriptEditorFrame::OnScriptSelected()
{
	const int row = m_script_list->GetSelection();
	if (row >= 0 && row < static_cast<int>(m_script_ids.size()))
	{
		Open(m_script_ids[row]);
	}
}

void BehaviourScriptEditorFrame::OnRenameScript()
{
	if (!m_gd)
	{
		return;
	}
	const int row = m_script_list->GetSelection();
	if (row < 0 || row >= static_cast<int>(m_script_ids.size()))
	{
		return;
	}
	const int id = m_script_ids[row];
	const auto old_name = SpriteData::GetBehaviourDisplayName(id);
	wxTextEntryDialog dlg(this, "Display name for this behaviour script (used only in the editor; "
		"leave empty for its canonical name, " + Behaviours::GetScriptName(id) + "):",
		"Rename Behaviour Script", wxString(old_name));
	// Same validate-and-retry loop as EntityViewerFrame::OnRenameEntity().
	while (dlg.ShowModal() == wxID_OK)
	{
		const auto new_name = dlg.GetValue().ToStdWstring();
		if (new_name == old_name)
		{
			return;
		}
		if (new_name.empty() || new_name == utf8_to_wstr(Behaviours::GetScriptName(id)))
		{
			Labels::Remap(Labels::C_BEHAVIOURS, { { id, -1 } });
			RefreshScriptList();
			return;
		}
		if (BehaviourScriptDataViewModel::IsOtherScriptName(id, new_name))
		{
			wxMessageBox("\"" + wxString(new_name) + "\" is the canonical name of another behaviour script "
				"(BehaviourNNN): as a display name it would pass for that script.",
				"Rename Behaviour Script", wxOK | wxICON_ERROR, this);
			continue;
		}
		if (!Labels::IsValid(new_name, Labels::C_BEHAVIOURS, id))
		{
			wxMessageBox("The name must not be empty, must be unique, and must not contain "
				"non-printable characters.", "Rename Behaviour Script", wxOK | wxICON_ERROR, this);
			continue;
		}
		Labels::Update(Labels::C_BEHAVIOURS, id, new_name);
		RefreshScriptList();
		return;
	}
}

void BehaviourScriptEditorFrame::RefreshUsage()
{
	m_usage_pane->Freeze();
	m_usage_pane->DestroyChildren();
	wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

	const int script_id = GetOpenScriptId();
	if (!m_gd || script_id < 0)
	{
		sizer->Add(new wxStaticText(m_usage_pane, wxID_ANY, _("No script open.")), 0, wxALL, 6);
		m_usage_pane->SetSizer(sizer, true);
		m_usage_pane->FitInside();
		m_usage_pane->Thaw();
		return;
	}

	// Collect the matches first (cheap - GetRoomEntities is just a cached map lookup), then build
	// widgets only for a bounded number of them: a heavily-used behaviour can be placed by
	// hundreds of entities, and instantiating that many hyperlink/label controls is what made
	// this pane take seconds to appear. The cap keeps it instant; the rest collapse to a count.
	struct Use { uint16_t room; std::size_t entity_idx; uint8_t type; };
	std::vector<Use> uses;
	for (std::size_t room = 0; room < m_gd->GetRoomData()->GetRoomCount(); ++room)
	{
		const auto entities = m_gd->GetSpriteData()->GetRoomEntities(static_cast<uint16_t>(room));
		for (std::size_t entity_idx = 0; entity_idx < entities.size(); ++entity_idx)
		{
			if (entities[entity_idx].GetBehaviour() == script_id)
			{
				uses.push_back({ static_cast<uint16_t>(room), entity_idx, entities[entity_idx].GetType() });
			}
		}
	}

	if (uses.empty())
	{
		sizer->Add(new wxStaticText(m_usage_pane, wxID_ANY,
			_("No room entities use this behaviour.")), 0, wxALL, 6);
		m_usage_pane->SetSizer(sizer, true);
		m_usage_pane->FitInside();
		m_usage_pane->Thaw();
		return;
	}

	constexpr std::size_t kMaxVisible = 60;
	const std::size_t shown = std::min(uses.size(), kMaxVisible);
	for (std::size_t i = 0; i < shown; ++i)
	{
		const auto& use = uses[i];
		const auto rname = m_gd->GetRoomData()->GetRoomDisplayName(use.room);

		// The room name is a hyperlink back to that room (same nav mechanism and style as the
		// entity editor's stats panel); the entity detail follows as plain text.
		wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
		auto* link = new wxHyperlinkCtrl(m_usage_pane, wxID_ANY,
			StrWPrintf(L"[%03d] %ls", static_cast<int>(use.room), rname.c_str()), wxEmptyString);
		const wxString path = L"Rooms/" + rname;
		link->Bind(wxEVT_HYPERLINK, [this, path](wxHyperlinkEvent&) { NavigateTo(path); });
		row->Add(link, 0, wxALIGN_CENTER_VERTICAL);
		row->Add(new wxStaticText(m_usage_pane, wxID_ANY,
			StrWPrintf(L" - Entity %d, %ls", static_cast<int>(use.entity_idx + 1),
				SpriteData::GetEntityDisplayName(use.type).c_str())),
			0, wxALIGN_CENTER_VERTICAL);
		sizer->Add(row, 0, wxLEFT | wxRIGHT | wxTOP, 6);
	}
	if (uses.size() > shown)
	{
		sizer->Add(new wxStaticText(m_usage_pane, wxID_ANY,
			StrWPrintf(L"...and %d more", static_cast<int>(uses.size() - shown))),
			0, wxALL, 6);
	}
	sizer->AddSpacer(6);

	m_usage_pane->SetSizer(sizer, true);
	m_usage_pane->FitInside();
	m_usage_pane->Thaw();
}

void BehaviourScriptEditorFrame::NavigateTo(const wxString& path)
{
	if (path.IsEmpty())
	{
		return;
	}
	// Same navigation mechanism the other editors use - the event bubbles up to MainFrame, which
	// resolves the path (the Rooms node carries the room number) and opens that room.
	wxCommandEvent evt(EVT_GO_TO_NAV_ITEM);
	evt.SetString(path);
	evt.SetClientData(this);
	wxPostEvent(this, evt);
}

void BehaviourScriptEditorFrame::OnSaveAsYaml()
{
	// GetScriptName throws outside 0-1023, and nothing may escape this handler: no open script,
	// nothing to export.
	if (m_gd && m_script_id >= 0 && m_script_id < Behaviours::MAX_SCRIPTS)
	{
		const wxString default_file = Behaviours::GetScriptName(m_script_id) + ".yaml";
		wxFileDialog fd(this, _("Export Script as YAML"), "", default_file, "YAML file (*.yaml)|*.yaml|All Files (*.*)|*.*", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
		if (fd.ShowModal() != wxID_CANCEL)
		{
			try
			{
				SaveAsYaml(fd.GetPath().ToStdString(), m_script_id);
			}
			catch (const std::exception& e)
			{
				wxMessageBox(std::string("Error when exporting YAML:\n") + e.what());
			}
		}
	}
}

void BehaviourScriptEditorFrame::OnSaveAllAsYaml()
{
	if (m_gd)
	{
		wxDirDialog dd(this, "Select YAML Export Directory");
		if (dd.ShowModal() != wxID_CANCEL)
		{
			try
			{
				SaveAllAsYaml(dd.GetPath().ToStdString());
			}
			catch (const std::exception& e)
			{
				wxMessageBox(std::string("Error when exporting YAML (nothing was written):\n") + e.what());
			}
		}
	}
}

void BehaviourScriptEditorFrame::OnLoadFromYaml()
{
	if (m_gd)
	{
		wxFileDialog fd(this, _("Import Script from YAML"), "", "", "YAML Files (*.yml, *.yaml)|*.yml;*.yaml|All Files (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
		if (fd.ShowModal() != wxID_CANCEL)
		{
			try
			{
				int script_id = LoadFromYaml(fd.GetPath().ToStdString());
				// The import can rename the script (or introduce a new id) - rebuild the list
				// so its labels match before re-selecting.
				RefreshScriptList();
				if (script_id >= 0)
				{
					Open(script_id);
				}
			}
			catch (std::exception& e)
			{
				wxMessageBox(std::string("Error when parsing YAML:\n") + e.what());
			}
		}
	}
}

void BehaviourScriptEditorFrame::OnLoadAllFromYaml()
{
	if (m_gd)
	{
		wxDirDialog dd(this, "Select YAML Import Directory");
		if (dd.ShowModal() != wxID_CANCEL)
		{
			try
			{
				LoadAllFromYaml(dd.GetPath().ToStdString());
			}
			catch (const std::exception& e)
			{
				wxMessageBox(std::string("Error when parsing YAML (nothing was imported):\n") + e.what());
			}
			// Imports can rename scripts - see OnLoadFromYaml().
			RefreshScriptList();
		}
		Open(m_script_id);
	}
}

namespace
{

std::string ScriptYaml(const std::shared_ptr<GameData>& gd, int behaviour_id)
{
	return BehaviourYamlConverter::ToYaml(behaviour_id,
		wstr_to_utf8(gd->GetSpriteData()->GetBehaviourDisplayName(behaviour_id)),
		gd->GetSpriteData()->GetScript(behaviour_id).second);
}

void WriteYamlFile(const std::filesystem::path& path, const std::string& yaml)
{
	std::ofstream ofs(path, std::ios::binary | std::ios::out);
	ofs << yaml;
	ofs.close();
	if (!ofs)
	{
		throw std::runtime_error("Unable to write " + path.string());
	}
}

std::string ReadYamlFile(const std::filesystem::path& path)
{
	std::ifstream ifs(path, std::ios::binary);
	std::stringstream yaml;
	yaml << ifs.rdbuf();
	if (!ifs)
	{
		throw std::runtime_error("Unable to read " + path.string());
	}
	return yaml.str();
}

struct ImportedName
{
	int id;
	std::string name;   // the YAML's Name
	std::string source; // the file it came from, for errors
};

// Sets the behaviour labels from imported names: the canonical name (Behaviours::GetScriptName)
// or an empty one leaves the script without a label. All or nothing: if a name cannot be a label
// (another script's canonical name, not unique among all labels, or not a valid label), nothing
// changes and this throws.
void ApplyImportedNames(const std::vector<ImportedName>& names)
{
	for (const auto& n : names)
	{
		if (BehaviourScriptDataViewModel::IsOtherScriptName(n.id, utf8_to_wstr(n.name)))
		{
			throw std::runtime_error(n.source + ": Name \"" + n.name + "\" cannot be used as the display name of " +
				Behaviours::GetScriptName(n.id) + ": it is the canonical name of another script.");
		}
	}
	std::map<int, std::wstring> old_labels;
	std::map<int, int> drop;
	for (const auto& n : names)
	{
		if (const auto label = Labels::Get(Labels::C_BEHAVIOURS, n.id))
		{
			old_labels.emplace(n.id, *label);
		}
		drop.emplace(n.id, -1);
	}
	// Drop the old labels first, so that names may move between scripts.
	Labels::Remap(Labels::C_BEHAVIOURS, drop);
	for (const auto& n : names)
	{
		if (n.name.empty() || n.name == Behaviours::GetScriptName(n.id))
		{
			continue;
		}
		if (!Labels::Update(Labels::C_BEHAVIOURS, n.id, utf8_to_wstr(n.name)))
		{
			Labels::Remap(Labels::C_BEHAVIOURS, drop);
			for (const auto& [id, label] : old_labels)
			{
				Labels::Update(Labels::C_BEHAVIOURS, id, label);
			}
			throw std::runtime_error(n.source + ": Name \"" + n.name + "\" cannot be used as the display name of " +
				Behaviours::GetScriptName(n.id) + ": names must be unique among all labels and valid labels.");
		}
	}
}

} // namespace

// Throws (from ToYaml) before writing anything if the script is invalid, or if the scripts
// couldn't be read (saying why, as Export All does).
bool BehaviourScriptEditorFrame::SaveAsYaml(const std::string& filename, int behaviour_id)
{
	if (const auto& unread = m_gd->GetSpriteData()->GetScriptsError(); !unread.empty())
	{
		throw std::runtime_error("The behaviour scripts couldn't be read: " + unread);
	}
	WriteYamlFile(filename, ScriptYaml(m_gd, behaviour_id));
	return true;
}

// Writes Behaviour000.yaml .. Behaviour1023.yaml; every script is converted first, so an
// invalid one stops the export before any file is written.
bool BehaviourScriptEditorFrame::SaveAllAsYaml(const std::string& dirname)
{
	if (const auto& unread = m_gd->GetSpriteData()->GetScriptsError(); !unread.empty())
	{
		throw std::runtime_error("The behaviour scripts couldn't be read: " + unread);
	}
	std::filesystem::path dir(dirname);
	std::vector<std::pair<std::filesystem::path, std::string>> files;
	for (const auto& script : m_gd->GetSpriteData()->GetScriptNames())
	{
		files.emplace_back(dir / (Behaviours::GetScriptName(script.first) + ".yaml"), ScriptYaml(m_gd, script.first));
	}
	for (const auto& [path, yaml] : files)
	{
		WriteYamlFile(path, yaml);
	}
	return true;
}

// Imports one script (its Index says which), replacing it and its display name. Throws, changing
// nothing, if the file is not a valid behaviour script document.
int BehaviourScriptEditorFrame::LoadFromYaml(const std::string& filename)
{
	const std::string file = std::filesystem::path(filename).filename().string();
	int behaviour_id = -1;
	std::string behaviour_name;
	std::vector<Behaviours::Command> result;
	try
	{
		result = BehaviourYamlConverter::FromYaml(ReadYamlFile(filename), behaviour_id, behaviour_name);
	}
	catch (const std::exception& e)
	{
		throw std::runtime_error(file + ": " + e.what());
	}
	if (!m_gd)
	{
		return -1;
	}
	// What saving would refuse (FromYaml checked each command, not the script's length or the
	// input playback table): refused here, so an import never leaves an unsaveable project.
	const std::string problem = BehaviourScriptDataViewModel::CheckScript(m_gd, behaviour_id, result);
	if (!problem.empty())
	{
		throw std::runtime_error(file + ": " + problem);
	}
	// The name first: it is the only part that can still be refused, and then nothing changes.
	ApplyImportedNames({ { behaviour_id, behaviour_name, file } });
	m_gd->GetSpriteData()->SetScript(behaviour_id, result);
	return behaviour_id;
}

// Reads every .yml/.yaml file first and imports only if they parse and hold every script
// 0-1023 exactly once (as Export All writes them), refusing two files for one script; errors
// name the file.
bool BehaviourScriptEditorFrame::LoadAllFromYaml(const std::string& dirname)
{
	struct Imported { std::string name; std::vector<Behaviours::Command> cmds; std::string file; };
	std::map<int, Imported> imported;
	std::filesystem::path dir(dirname);
	for (const auto& path : std::filesystem::directory_iterator{ dir })
	{
		if (!path.is_regular_file())
		{
			continue;
		}
		const std::string extension = str_to_lower(path.path().extension().string());
		if (extension != ".yml" && extension != ".yaml")
		{
			continue;
		}
		const std::string file = path.path().filename().string();
		int id = -1;
		std::string name;
		std::vector<Behaviours::Command> cmds;
		try
		{
			cmds = BehaviourYamlConverter::FromYaml(ReadYamlFile(path.path()), id, name);
		}
		catch (const std::exception& e)
		{
			throw std::runtime_error(file + ": " + e.what());
		}
		const auto [it, added] = imported.emplace(id, Imported{ name, std::move(cmds), file });
		if (!added)
		{
			throw std::runtime_error(file + " and " + it->second.file + " are both " + Behaviours::GetScriptName(id));
		}
	}
	// The game has exactly Behaviours::MAX_SCRIPTS scripts, each id looked up without a bound.
	for (int id = 0; id < Behaviours::MAX_SCRIPTS; ++id)
	{
		if (imported.count(id) == 0)
		{
			throw std::runtime_error("No file holds " + Behaviours::GetScriptName(id) + " (Index: " + std::to_string(id) +
				"): the directory must hold all " + std::to_string(Behaviours::MAX_SCRIPTS) + " scripts, as Export All writes them.");
		}
	}
	// What saving would refuse - see LoadFromYaml(). Errors name the script (BehaviourNNN, also
	// the file name Export All gives it).
	Behaviours::ScriptMap all;
	for (const auto& [id, script] : imported)
	{
		all.emplace(id, std::make_pair(Behaviours::GetScriptName(id), script.cmds));
	}
	BehaviourScriptDataViewModel::CheckWriteBack(m_gd, all);
	std::vector<ImportedName> names;
	for (const auto& [id, script] : imported)
	{
		names.push_back({ id, script.name, script.file });
	}
	ApplyImportedNames(names);
	for (const auto& [id, script] : imported)
	{
		m_gd->GetSpriteData()->SetScript(id, script.cmds);
	}
	return true;
}

void BehaviourScriptEditorFrame::InitProperties(wxPropertyGridManager& props) const
{
	if (m_gd && m_script_id != -1 && ArePropsInitialised() == false)
	{
		props.GetGrid()->Clear();
		EditorFrame::InitProperties(props);
		RefreshProperties(props);
	}
}

void BehaviourScriptEditorFrame::UpdateProperties(wxPropertyGridManager& props) const
{
	EditorFrame::UpdateProperties(props);
	if (ArePropsInitialised() == true)
	{
		if (m_reset_props)
		{
			props.GetGrid()->ClearModifiedStatus();
			m_reset_props = false;
		}
		RefreshProperties(props);
	}
}

void BehaviourScriptEditorFrame::RefreshProperties(wxPropertyGridManager& props) const
{
	if (m_gd != nullptr && m_script_id != -1)
	{
		props.GetGrid()->Freeze();
		props.GetGrid()->Thaw();
	}
}

void BehaviourScriptEditorFrame::OnPropertyChange(wxPropertyGridEvent& evt)
{
	auto* ctrl = static_cast<wxPropertyGridManager*>(evt.GetEventObject());
	wxPGProperty* property = evt.GetProperty();
	if (property == nullptr || m_gd == nullptr || m_script_id == -1)
	{
		return;
	}
	ctrl->GetGrid()->Freeze();
	ctrl->GetGrid()->Thaw();
}

void BehaviourScriptEditorFrame::InitMenu(wxMenuBar& menu, ImageList& /*ilist*/) const
{
	ClearMenu(menu);
	auto& fileMenu = *menu.GetMenu(menu.FindMenu("File"));
	AddMenuItem(fileMenu, 0, ID_FILE_EXPORT_YML, "Export Script as YAML...");
	AddMenuItem(fileMenu, 1, ID_FILE_EXPORT_ALL_YML, "Export All Scripts as YAML...");
	AddMenuItem(fileMenu, 2, ID_FILE_IMPORT_YML, "Import Script from YAML...");
	AddMenuItem(fileMenu, 3, ID_FILE_IMPORT_ALL_YML, "Import All Scripts from YAML...");

	m_mgr.Update();
	UpdateUI();
}

void BehaviourScriptEditorFrame::OnMenuClick(wxMenuEvent& evt)
{
	switch (evt.GetId())
	{
	case ID_FILE_EXPORT_YML:
		OnSaveAsYaml();
		break;
	case ID_FILE_EXPORT_ALL_YML:
		OnSaveAllAsYaml();
		break;
	case ID_FILE_IMPORT_YML:
		OnLoadFromYaml();
		break;
	case ID_FILE_IMPORT_ALL_YML:
		OnLoadAllFromYaml();
		break;
	default:
		break;
	}
}

void BehaviourScriptEditorFrame::ClearMenu(wxMenuBar& menu) const
{
	EditorFrame::ClearMenu(menu);
}
