#include <behaviours/BehaviourScriptDataViewModel.h>
#include <behaviours/BehaviourCommandDataViewRenderer.h>

#include <algorithm>
#include <exception>
#include <regex>
#include <stdexcept>
#include <variant>

#include <landstalker/misc/Utils.h>

BehaviourScriptDataViewModel::BehaviourScriptDataViewModel(std::shared_ptr<Landstalker::GameData> gd, int script_id)
  : BaseDataViewModel(),
	m_gd(gd),
	m_script_id(script_id)
{
	Initialise();
}

const Landstalker::Behaviours::Command* BehaviourScriptDataViewModel::GetCommand(unsigned int row) const
{
	return row < m_commands.size() ? &m_commands[row] : nullptr;
}

bool BehaviourScriptDataViewModel::FallsThrough() const
{
	return m_error.empty() && Landstalker::Behaviours::FallsThrough(m_commands);
}

void BehaviourScriptDataViewModel::SetChangeHandler(std::function<void()> handler)
{
	m_change_handler = std::move(handler);
}

const std::string& BehaviourScriptDataViewModel::GetError() const
{
	return m_error;
}

std::string BehaviourScriptDataViewModel::GetProblem() const
{
	if (!m_error.empty())
	{
		return {};
	}
	return CheckScript(m_gd, m_script_id, m_commands);
}

int BehaviourScriptDataViewModel::GetInputSequenceCount() const
{
	return GetInputSequenceCount(m_gd);
}

int BehaviourScriptDataViewModel::GetInputSequenceCount(const std::shared_ptr<Landstalker::GameData>& gd)
{
	if (!gd)
	{
		return -1;
	}
	// The count SpriteData's PackBehaviours checks against when saving.
	const auto& table = gd->GetSpriteData()->GetInputPlayback();
	return static_cast<int>(std::count(table.cbegin(), table.cend(), 0x80));
}

std::string BehaviourScriptDataViewModel::CheckScript(const std::shared_ptr<Landstalker::GameData>& gd, int id,
	const std::vector<Landstalker::Behaviours::Command>& cmds)
{
	using namespace Landstalker;
	if (id < 0 || id >= Behaviours::MAX_SCRIPTS)
	{
		return {};
	}
	try
	{
		// Pack needs the complete set: the other scripts empty, so only this one is checked.
		Behaviours::ScriptMap all;
		for (int i = 0; i < Behaviours::MAX_SCRIPTS; ++i)
		{
			all.emplace_hint(all.cend(), i, std::make_pair(Behaviours::GetScriptName(i), std::vector<Behaviours::Command>()));
		}
		all[id].second = cmds;
		CheckWriteBack(gd, all);
	}
	catch (const std::exception& e)
	{
		return e.what();
	}
	return {};
}

void BehaviourScriptDataViewModel::CheckWriteBack(const std::shared_ptr<Landstalker::GameData>& gd, const Landstalker::Behaviours::ScriptMap& scripts)
{
	using namespace Landstalker;
	// SpriteData's PackBehaviours (static there), in its order and words, so what the status
	// line and imports say is what saving would.
	if (gd && !gd->GetSpriteData()->GetScriptsError().empty())
	{
		throw std::runtime_error("The behaviour scripts can't be written: they couldn't be read (" +
			gd->GetSpriteData()->GetScriptsError() + ")");
	}
	for (const auto& [id, script] : scripts)
	{
		for (std::size_t c = 0; c < script.second.size(); ++c)
		{
			for (const auto& [name, value, type] : script.second[c].params)
			{
				const int* slot = std::get_if<int>(&value);
				if (type == Behaviours::ParamType::SPRITE_SLOT && slot && *slot >= GAME_SPRITE_SLOTS)
				{
					throw std::runtime_error(script.first + " #" + std::to_string(c + 1) + ": " +
						Behaviours::GetCommand(script.second[c].command).name + ": " + name + " " + std::to_string(*slot) +
						" names no sprite of the game's " + std::to_string(GAME_SPRITE_SLOTS) + " (0-" +
						std::to_string(GAME_SPRITE_SLOTS - 1) + ")");
				}
			}
		}
	}
	if (const int sequences = GetInputSequenceCount(gd); sequences >= 0)
	{
		Behaviours::ValidateInputScripts(scripts, sequences);
	}
	Behaviours::Pack(scripts);
}

bool BehaviourScriptDataViewModel::IsOtherScriptName(int id, const std::wstring& name)
{
	static const std::wregex CANONICAL(L"Behaviour[0-9]+");
	return std::regex_match(name, CANONICAL) &&
		(id < 0 || id >= Landstalker::Behaviours::MAX_SCRIPTS || name != Landstalker::utf8_to_wstr(Landstalker::Behaviours::GetScriptName(id)));
}

void BehaviourScriptDataViewModel::NotifyChanged()
{
	if (m_change_handler)
	{
		m_change_handler();
	}
}

void BehaviourScriptDataViewModel::Initialise()
{
	m_commands.clear();
	m_error.clear();
	if (m_gd && m_script_id >= 0)
	{
		if (const auto& unread = m_gd->GetSpriteData()->GetScriptsError(); !unread.empty())
		{
			// SpriteData loaded no scripts at all: say why, not just that this one is missing.
			m_error = "The behaviour scripts couldn't be read, so there are none to edit, and the project "
				"can't be saved as asm or ROM: " + unread;
			Reset(GetRowCount());
			return;
		}
		try
		{
			m_commands = m_gd->GetSpriteData()->GetScript(m_script_id).second;
		}
		catch (const std::exception& e)
		{
			m_error = e.what();
		}
	}
	Reset(GetRowCount());
}

void BehaviourScriptDataViewModel::CommitData()
{
	// Commands are stored as edited, even mid-edit invalid ones (e.g. a goto whose target was
	// just deleted): Behaviours::Pack() refuses those when the project is saved.
	if (m_gd && m_script_id >= 0 && m_error.empty())
	{
		try
		{
			m_gd->GetSpriteData()->SetScript(m_script_id, m_commands);
		}
		catch (const std::exception& e)
		{
			m_error = e.what();
		}
	}
	NotifyChanged();
}

unsigned int BehaviourScriptDataViewModel::GetColumnCount() const
{
	return 2;
}

unsigned int BehaviourScriptDataViewModel::GetRowCount() const
{
	return static_cast<unsigned int>(m_commands.size());
}

wxString BehaviourScriptDataViewModel::GetColumnHeader(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return "Index";
	case 1:
		return "Command";
	default:
		return "???";
	}
}

wxArrayString BehaviourScriptDataViewModel::GetColumnChoices(unsigned int /*col*/) const
{
	return wxArrayString();
}

wxString BehaviourScriptDataViewModel::GetColumnType(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return "long";
	case 1:
		return "string";
	default:
		return "???";
	}
}

void BehaviourScriptDataViewModel::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const
{
	if (row >= GetRowCount())
	{
		return;
	}
	switch (col)
	{
	case 0:
		// 1-based, deliberately: this is the same instruction number GoToInstruction's Command
		// parameter targets (see Behaviours::Unpack()'s labels map) and the "# <Command #N>"
		// numbering the YAML export uses, so the two stay directly cross-referenceable.
		variant = static_cast<long>(row + 1);
		break;
	case 1:
		// Commands travel through the variant pipeline in their single-command YAML form -
		// see BehaviourCommand::Serialise(). FromUTF8, not the locale-dependent wxString(std::
		// string) ctor: the YAML embeds label names (flag/sound/cutscene comments) that can be
		// non-ASCII UTF-8, which the locale codec would garble or drop entirely on Windows.
		variant = wxString::FromUTF8(BehaviourCommand::Serialise(m_commands[row]));
		break;
	default:
		break;
	}
}

bool BehaviourScriptDataViewModel::GetAttrByRow(unsigned int /*row*/, unsigned int /*col*/, wxDataViewItemAttr& /*attr*/) const
{
	return false;
}

bool BehaviourScriptDataViewModel::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col)
{
	if (row >= GetRowCount())
	{
		return false;
	}
	switch (col)
	{
	case 1:
	{
		const auto cmd = BehaviourCommand::Deserialise(std::string(variant.GetString().utf8_str()));
		if (!cmd)
		{
			return false;
		}
		m_commands[row] = *cmd;
		CommitData();
		return true;
	}
	default:
		break;
	}
	return false;
}

bool BehaviourScriptDataViewModel::DeleteRow(unsigned int row)
{
	if (row < GetRowCount())
	{
		m_commands.erase(m_commands.begin() + row);
		CommitData();
		RowDeleted(row);
		return true;
	}
	return false;
}

bool BehaviourScriptDataViewModel::AddRow(unsigned int row)
{
	if (row <= GetRowCount())
	{
		m_commands.insert(m_commands.begin() + row,
			BehaviourCommand::MakeDefault(Landstalker::Behaviours::CommandType::PAUSE));
		CommitData();
		RowInserted(row);
		return true;
	}
	return false;
}

bool BehaviourScriptDataViewModel::SwapRows(unsigned int r1, unsigned int r2)
{
	if (r1 < GetRowCount() && r2 < GetRowCount() && r1 != r2)
	{
		std::swap(m_commands[r1], m_commands[r2]);
		CommitData();
		RowChanged(r1);
		RowChanged(r2);
		return true;
	}
	return false;
}

void BehaviourScriptDataViewModel::InitControl(wxDataViewCtrl* ctrl) const
{
	// Index
	ctrl->InsertColumn(0, new wxDataViewColumn(this->GetColumnHeader(0),
		new wxDataViewTextRenderer("long"), 0, 64, wxALIGN_LEFT));
	// Command - the host control (BehaviourScriptEditorCtrl) resizes this column to fill the
	// remaining width on every layout, so it needs no forced minimum here (a large SetMinWidth()
	// would force a horizontal scrollbar in the narrower Entity Properties tab).
	wxDataViewColumn* command_column = new wxDataViewColumn(this->GetColumnHeader(1),
		new BehaviourCommandDataViewRenderer(wxDATAVIEW_CELL_EDITABLE,
			[this]() { return GetRowCount(); }, [this]() { return GetInputSequenceCount(); }), 1, -1, wxALIGN_LEFT);
	ctrl->InsertColumn(1, command_column);
}
