#include <script/ScriptDataViewModel.h>
#include <script/ScriptLineEdits.h>
#include <script/ScriptDataViewRenderer.h>

#include <algorithm>

ScriptDataViewModel::ScriptDataViewModel(std::shared_ptr<Landstalker::GameData> gd)
  : BaseDataViewModel(),
	m_gd(gd)
{
	Initialise();
}

ScriptDataViewModel::ScriptDataViewModel(std::shared_ptr<Landstalker::GameData> gd, unsigned int start, unsigned int count)
  : BaseDataViewModel(),
	m_gd(gd),
	m_start(start),
	m_window_count(static_cast<int>(std::min(count, 65536u)))
{
	Initialise();
}

void ScriptDataViewModel::Initialise()
{
	if (m_gd && m_gd->GetScriptData())
	{
		m_script = m_gd->GetScriptData()->GetScript();
	}
	else
	{
		m_script.reset();
	}
	Reset(GetRowCount());
}

void ScriptDataViewModel::CommitData()
{
	// Edits are applied directly to the shared script.
}

unsigned int ScriptDataViewModel::GetColumnCount() const
{
	return 2;
}

unsigned int ScriptDataViewModel::GetRowCount() const
{
	if (!m_script) return 0;
	const auto total = static_cast<unsigned int>(m_script->GetScriptLineCount());
	if (m_window_count < 0)
	{
		return total;
	}
	if (m_start >= total)
	{
		return 0;
	}
	// m_window_count is kept in step by AddRow()/DeleteRow(); the clamp is a safety net for
	// script mutations made elsewhere while this windowed model is alive.
	return std::min(static_cast<unsigned int>(m_window_count), total - m_start);
}

wxString ScriptDataViewModel::GetColumnHeader(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return "Index";
	case 1:
		return "Value";
	default:
		return "???";
	}
}

wxArrayString ScriptDataViewModel::GetColumnChoices(unsigned int /*col*/) const
{
	return wxArrayString();
}

wxString ScriptDataViewModel::GetColumnType(unsigned int col) const
{
	switch (col)
	{
	case 0:
	case 1:
		return "long";
	default:
		return "???";
	}
}

void ScriptDataViewModel::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const
{
	if (row >= GetRowCount())
	{
		return;
	}
	switch (col)
	{
	case 0:
	case 1:
		// The renderer/editor resolve the real entry straight from GameData using this absolute
		// script line index - see ScriptDataViewRenderer::SetValue()/CreateEditorCtrl(). It's also
		// what the Index column displays, so a windowed model shows true script IDs.
		variant = static_cast<long>(ToScriptLine(row));
		break;
	default:
		break;
	}
}

bool ScriptDataViewModel::GetAttrByRow(unsigned int /*row*/, unsigned int /*col*/, wxDataViewItemAttr& /*attr*/) const
{
	return false;
}

bool ScriptDataViewModel::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col)
{
	if (row >= GetRowCount())
	{
		return false;
	}
	switch(col)
	{
	case 1:
	{
		if (!variant.IsType("long") || variant.GetLong() < 0 || variant.GetLong() > 0xFFFF) return false;
		auto entry = Landstalker::ScriptTableEntry::FromBytes(static_cast<uint16_t>(variant.GetLong()));
		if (!CanChangeRowType(row, entry->GetType()))
		{
			return false;
		}
		if (IsSegment())
		{
			entry->SetEnd(row + 1 == GetRowCount());
		}
		m_script->SetScriptLine(ToScriptLine(row), std::move(entry));
		return true;
	}
	default:
		break;
	}
	return false;
}

bool ScriptDataViewModel::ChangeRowType(unsigned int row, Landstalker::ScriptTableEntryType new_type)
{
	if (!CanChangeRowType(row, new_type))
	{
		return false;
	}
	const auto& old_entry = m_script->GetScriptLine(ToScriptLine(row));
	if (old_entry.GetType() == new_type) return true;
	auto new_entry = Landstalker::ScriptTableEntry::MakeEntry(new_type);
	new_entry->SetClear(old_entry.GetClear());
	new_entry->SetEnd(IsSegment() ? row + 1 == GetRowCount() : old_entry.GetEnd());
	new_entry->SetData(old_entry.GetData());
	m_script->SetScriptLine(ToScriptLine(row), std::move(new_entry));
	RowChanged(row);
	return true;
}

// Play Cutscene ends execution independently of the End bit. Keep it last
// in a segment, and put appended dialogue immediately before it.
unsigned int ScriptDataViewModel::AppendPosition() const
{
	const auto count = GetRowCount();
	if (IsSegment() && count && m_script->GetScriptLine(ToScriptLine(count - 1)).GetType()
		== Landstalker::ScriptTableEntryType::PLAY_CUTSCENE)
	{
		return count - 1;
	}
	return count;
}

bool ScriptDataViewModel::CanAddRow(unsigned int row, Landstalker::ScriptTableEntryType type) const
{
	// Script references are 16-bit absolute line numbers.
	if (!m_script || m_start > m_script->GetScriptLineCount() || m_script->GetScriptLineCount() >= 65536)
		return false;
	return row <= AppendPosition() && (!IsSegment() || type != Landstalker::ScriptTableEntryType::PLAY_CUTSCENE
		|| row == GetRowCount());
}

bool ScriptDataViewModel::CanChangeRowType(unsigned int row, Landstalker::ScriptTableEntryType type) const
{
	return row < GetRowCount() && (!IsSegment() || type != Landstalker::ScriptTableEntryType::PLAY_CUTSCENE
		|| row + 1 == GetRowCount());
}

bool ScriptDataViewModel::CanDeleteRow(unsigned int row) const
{
	return row < GetRowCount() && GetRowCount() > 1;
}

bool ScriptDataViewModel::CanSwapRows(unsigned int first, unsigned int second) const
{
	const auto limit = AppendPosition();
	return first != second && first < limit && second < limit;
}

// Row IDs are positions. Rebuild the virtual list after a size change so GTK
// updates its visible rows and all shifted absolute script indices together.
bool ScriptDataViewModel::DeleteRow(unsigned int row)
{
	if (CanDeleteRow(row))
	{
		if (IsSegment()) m_window_count = static_cast<int>(GetRowCount());
		ScriptLineEdits::Delete(*m_gd->GetScriptData(), ToScriptLine(row));
		if (m_window_count > 0)
		{
			--m_window_count;
			if (row == GetRowCount())
			{
				m_script->SetScriptLineEnd(ToScriptLine(row - 1), true);
			}
		}
		Reset(GetRowCount());
		return true;
	}
	return false;
}

bool ScriptDataViewModel::AddRow(unsigned int row)
{
	return AddRow(row, Landstalker::ScriptTableEntryType::STRING);
}

bool ScriptDataViewModel::AddRow(unsigned int row, Landstalker::ScriptTableEntryType type)
{
	if (CanAddRow(row, type))
	{
		if (IsSegment()) m_window_count = static_cast<int>(GetRowCount());
		ScriptLineEdits::Insert(*m_gd->GetScriptData(), ToScriptLine(row), type, m_window_count > 0 && row == 0);
		if (m_window_count >= 0)
		{
			++m_window_count;
			if (row + 1 == GetRowCount())
			{
				if (row > 0)
				{
					m_script->SetScriptLineEnd(ToScriptLine(row - 1), false);
				}
				m_script->SetScriptLineEnd(ToScriptLine(row), true);
			}
		}
		Reset(GetRowCount());
		return true;
	}
	return false;
}

bool ScriptDataViewModel::SwapRows(unsigned int r1, unsigned int r2)
{
	if (CanSwapRows(r1, r2))
	{
		m_script->SwapScriptLines(ToScriptLine(r1), ToScriptLine(r2));
		if (IsSegment())
		{
			m_script->SetScriptLineEnd(ToScriptLine(r1), r1 + 1 == GetRowCount());
			m_script->SetScriptLineEnd(ToScriptLine(r2), r2 + 1 == GetRowCount());
		}
		RowChanged(r1);
		RowChanged(r2);
		return true;
	}
	return false;
}

void ScriptDataViewModel::InitControl(wxDataViewCtrl* ctrl) const
{
	// Index
	ctrl->InsertColumn(0, new wxDataViewColumn(this->GetColumnHeader(0),
		new wxDataViewTextRenderer("long"), 0, 64, wxALIGN_LEFT));
	// Value (includes Clear/End, folded into the STRING editor/renderer specifically)
	wxDataViewColumn* value_column = new wxDataViewColumn(this->GetColumnHeader(1),
		new ScriptDataViewRenderer(wxDATAVIEW_CELL_EDITABLE, m_gd), 1, -1, wxALIGN_LEFT);
	// ScriptDataViewRenderer::GetSize() intentionally reports a modest per-type width (needed to
	// keep the floating editor correctly positioned - see its comment), which would otherwise also
	// pull in this auto-fill (-1) column's own grow-only natural width. Pin an explicit floor here,
	// independent of that, so normal (non-editing) display stays comfortably wide regardless.
	value_column->SetMinWidth(800);
	ctrl->InsertColumn(1, value_column);
}
