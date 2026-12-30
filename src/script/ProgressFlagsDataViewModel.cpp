#include <script/ProgressFlagsDataViewModel.h>
#include <misc/LookupDataViewRenderer.h>

#include <numeric>

using Landstalker::ProgressFlags;

ProgressFlagsDataViewModel::ProgressFlagsDataViewModel(std::shared_ptr<Landstalker::GameData> gd)
	: BaseDataViewModel(),
	  m_gd(gd)
{
	Initialise();
}

bool ProgressFlagsDataViewModel::IsLoaded() const
{
	const auto scripts = m_gd ? m_gd->GetScriptData() : nullptr;
	return scripts && scripts->HasTables() && scripts->GetProgressFlagsFuncs();
}

void ProgressFlagsDataViewModel::Initialise()
{
	if (IsLoaded())
		m_flags = ProgressFlags::GetFlags(*m_gd->GetScriptData()->GetProgressFlagsFuncs());
	else
		m_flags.clear();
	Reset(GetRowCount());
}

void ProgressFlagsDataViewModel::CommitData()
{
	if (!IsLoaded() || m_flags.empty()) return;
	ReplaceMapping(ProgressFlags::MakeAsm(m_flags));
}

void ProgressFlagsDataViewModel::ImportYaml(const std::string& yaml)
{
	if (!IsLoaded()) return;
	ReplaceMapping(ProgressFlags::FromYaml(yaml));
	Initialise();
}

void ProgressFlagsDataViewModel::ReplaceMapping(Landstalker::ScriptFunctionTable updated)
{
	auto table = m_gd->GetScriptData()->GetProgressFlagsFuncs();
	// Preserve other functions in a customised scriptflagcheck.asm.
	if (auto* func = table->GetMapping("GetFlagProgress"))
		*func = *updated.GetMapping("GetFlagProgress");
	else
		table->AddFunction(std::move(*updated.GetMapping("GetFlagProgress")));
}

unsigned int ProgressFlagsDataViewModel::GetColumnCount() const
{
	return 3;
}

unsigned int ProgressFlagsDataViewModel::GetRowCount() const
{
	return std::accumulate(m_flags.cbegin(), m_flags.cend(), 0U, [](unsigned int sum, const auto& q) {return sum + q.second.size(); });
}

std::pair<int, int> ProgressFlagsDataViewModel::GetQuestProgressFromRow(int row) const
{
	if (row < 0) return {-1, -1};
	for (const auto& [quest, steps] : m_flags)
	{
		if (row < static_cast<int>(steps.size())) return {quest, row};
		row -= static_cast<int>(steps.size());
	}
	return {-1, -1};
}

int ProgressFlagsDataViewModel::GetTotalQuests() const
{
	return m_flags.size();
}

int ProgressFlagsDataViewModel::GetNextFreeQuest() const
{
	for (int i = 0; i < ProgressFlags::QUEST_COUNT; ++i)
		if (!m_flags.count(static_cast<uint8_t>(i))) return i;
	return -1;
}

int ProgressFlagsDataViewModel::GetRowFromQuestProgress(int quest, int progress) const
{
	if (progress < 0 || progress >= GetTotalProgressInQuest(quest)) return -1;
	int row = progress;
	for (const auto& [id, steps] : m_flags)
	{
		if (id == quest) return row;
		row += static_cast<int>(steps.size());
	}
	return -1;
}

int ProgressFlagsDataViewModel::GetTotalProgressInQuest(int quest) const
{
	if (quest < 0 || quest >= ProgressFlags::QUEST_COUNT) return -1;
	const auto it = m_flags.find(static_cast<uint8_t>(quest));
	return it == m_flags.end() ? -1 : static_cast<int>(it->second.size());
}

wxString ProgressFlagsDataViewModel::GetColumnHeader(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return _("Quest");
	case 1:
		return _("Progress");
	case 2:
		return _("Flag");
	default:
		return "???";
	}
}

wxArrayString ProgressFlagsDataViewModel::GetColumnChoices(unsigned int col) const
{
	wxArrayString choices;
	if (col == 2)
	{
		choices.Alloc(ProgressFlags::FLAG_COUNT + 1);
		for (int i = 0; i < ProgressFlags::FLAG_COUNT; ++i)
			choices.Add(Landstalker::ScriptData::GetFlagDisplayName(i));
		choices.Add(_("<NONE>"));
	}
	return choices;
}

wxString ProgressFlagsDataViewModel::GetColumnType(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return "long";
	case 1:
		return "string";
	case 2:
		return "long";
	default:
		return "???";
	}
}

void ProgressFlagsDataViewModel::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const
{
	auto [quest, progress] = GetQuestProgressFromRow(row);
	if (quest == -1)
	{
		return;
	}
	long flag = m_flags.at(quest).at(progress);
	switch (col)
	{
	case 0:
		variant = static_cast<long>(quest);
		break;
	case 1:
		variant = Landstalker::StrPrintf("%d/%d (%d%%)", progress + 1, GetTotalProgressInQuest(quest),
			static_cast<int>(100.0 * (progress + 1) / GetTotalProgressInQuest(quest)));
		break;
	case 2:
		variant = static_cast<long>(flag == ProgressFlags::NONE ? ProgressFlags::FLAG_COUNT : flag);
		break;
	default:
		break;
	}
}

bool ProgressFlagsDataViewModel::GetAttrByRow(unsigned int /*row*/, unsigned int /*col*/, wxDataViewItemAttr& /*attr*/) const
{
	return false;
}

bool ProgressFlagsDataViewModel::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col)
{
	const auto [quest, progress] = GetQuestProgressFromRow(row);
	if (quest < 0 || col != 2 || !variant.IsType("long")) return false;
	const long index = variant.GetLong();
	if (index < 0 || index > ProgressFlags::FLAG_COUNT) return false;
	auto& flag = m_flags.at(quest).at(progress);
	const auto value = index == ProgressFlags::FLAG_COUNT ? ProgressFlags::NONE : static_cast<uint16_t>(index);
	if (flag == value) return true;
	flag = value;
	CommitData();
	return true;
}

void ProgressFlagsDataViewModel::RefreshProgress(int quest, int first)
{
	// Every percentage in the quest depends on the number of steps.
	for (int i = 0; i < GetTotalProgressInQuest(quest); ++i) RowValueChanged(first + i, 1);
}

bool ProgressFlagsDataViewModel::DeleteRow(unsigned int row)
{
	const auto [q, p] = GetQuestProgressFromRow(row);
	if (q < 0 || GetRowCount() <= 1) return false;
	auto& steps = m_flags.at(q);
	steps.erase(steps.begin() + p);
	if (steps.empty()) m_flags.erase(q);
	CommitData();
	RowDeleted(row);
	RefreshProgress(q, row - p);
	return true;
}

bool ProgressFlagsDataViewModel::AddRow(unsigned int row)
{
	const auto [q, p] = GetQuestProgressFromRow(row);
	if (q < 0 || GetTotalProgressInQuest(q) >= ProgressFlags::MAX_PROGRESS) return false;
	auto& steps = m_flags.at(q);
	steps.insert(steps.begin() + p, ProgressFlags::NONE);
	CommitData();
	RowInserted(row);
	RefreshProgress(q, row - p);
	return true;
}

bool ProgressFlagsDataViewModel::AppendRow(unsigned int row)
{
	const auto [q, p] = GetQuestProgressFromRow(row);
	if (q < 0 || GetTotalProgressInQuest(q) >= ProgressFlags::MAX_PROGRESS) return false;
	const int first = static_cast<int>(row) - p;
	const int added = first + GetTotalProgressInQuest(q);
	m_flags.at(q).push_back(ProgressFlags::NONE);
	CommitData();
	RowInserted(added);
	RefreshProgress(q, first);
	return true;
}

bool ProgressFlagsDataViewModel::DeleteQuest(unsigned int row)
{
	const int q = GetQuestProgressFromRow(row).first;
	if (q < 0 || GetTotalQuests() <= 1) return false;
	m_flags.erase(q);
	CommitData();
	Reset(GetRowCount());
	return true;
}

bool ProgressFlagsDataViewModel::AddQuest()
{
	const int quest = GetNextFreeQuest();
	if (quest < 0 || !IsLoaded()) return false;
	m_flags.emplace(quest, std::vector<uint16_t>{ProgressFlags::NONE});
	CommitData();
	RowInserted(GetRowFromQuestProgress(quest, 0));
	return true;
}

bool ProgressFlagsDataViewModel::SwapRows(unsigned int r1, unsigned int r2)
{
	const auto [q1, p1] = GetQuestProgressFromRow(r1);
	const auto [q2, p2] = GetQuestProgressFromRow(r2);
	if (q1 < 0 || q1 != q2 || p1 == p2) return false;
	auto& steps = m_flags.at(q1);
	if (steps[p1] == steps[p2]) return true;
	std::swap(steps[p1], steps[p2]);
	CommitData();
	RowValueChanged(r1, 2);
	RowValueChanged(r2, 2);
	return true;
}

void ProgressFlagsDataViewModel::InitControl(wxDataViewCtrl* ctrl) const
{
	// Quest
	ctrl->InsertColumn(0, new wxDataViewColumn(this->GetColumnHeader(0),
		new wxDataViewTextRenderer(GetColumnType(0)), 0, 80, wxALIGN_LEFT));
	// Progress
	ctrl->InsertColumn(1, new wxDataViewColumn(this->GetColumnHeader(1),
		new wxDataViewTextRenderer(GetColumnType(1)), 1, 120, wxALIGN_LEFT));
	// Flag (searchable name combo - replaces the old separate Flag spin + Description text columns)
	ctrl->InsertColumn(2, new wxDataViewColumn(this->GetColumnHeader(2),
		new LookupDataViewRenderer(wxDATAVIEW_CELL_EDITABLE, GetColumnChoices(2)), 2, 320, wxALIGN_LEFT));
}
