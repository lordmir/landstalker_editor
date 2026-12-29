#include <script/CharacterSfxDataViewModel.h>

CharacterSfxDataViewModel::CharacterSfxDataViewModel(std::shared_ptr<Landstalker::GameData> gd)
	: BaseDataViewModel(),
	  m_gd(gd)
{
	Initialise();
}

void CharacterSfxDataViewModel::Initialise()
{
	m_choices.Clear();
	m_choices.reserve(255);
	for (unsigned i = 0; i < 255; ++i)
	{
		auto name = Landstalker::Labels::Get(Landstalker::Labels::C_SOUNDS, i);
		m_choices.push_back(name.value_or(Landstalker::StrWPrintf("<%02X> ???", i)));
	}
	Reset(GetRowCount());
}

void CharacterSfxDataViewModel::CommitData()
{
	// SetValueByRow writes directly to StringData.
}

unsigned int CharacterSfxDataViewModel::GetColumnCount() const
{
	return 2;
}

unsigned int CharacterSfxDataViewModel::GetRowCount() const
{
	if (!m_gd)
	{
		return 0;
	}
	else
	{
		return std::min<std::size_t>(256, m_gd->GetStringData()->GetSpecialCharNameCount());
	}
}

wxString CharacterSfxDataViewModel::GetColumnHeader(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return _("Character");
	case 1:
		return _("Sound Effect");
	default:
		return "???";
	}
}

wxArrayString CharacterSfxDataViewModel::GetColumnChoices(unsigned int col) const
{
	switch (col)
	{
	case 1:
		return m_choices;
	default:
		return wxArrayString();
	}
}

wxString CharacterSfxDataViewModel::GetColumnType(unsigned int col) const
{
	switch (col)
	{
	case 0:
		return "string";
	case 1:
		return "long";
	default:
		return "???";
	}
}

void CharacterSfxDataViewModel::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const
{
	if (row >= GetRowCount())
	{
		return;
	}
	switch (col)
	{
	case 0:
		variant = Landstalker::StrWPrintf(L"(%02u) %ls", row, m_gd->GetStringData()->GetSpecialCharName(row).c_str());
		break;
	case 1:
		variant = static_cast<long>(m_gd->GetStringData()->GetCharacterTalkSound(static_cast<uint8_t>(row)));
		break;
	default:
		break;
	}
}

bool CharacterSfxDataViewModel::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col)
{
	if (row >= GetRowCount())
	{
		return false;
	}
	switch (col)
	{
	case 1:
		if (!variant.IsType("long") || variant.GetLong() < 0 || variant.GetLong() >= 255) return false;
		m_gd->GetStringData()->SetCharacterTalkSound(static_cast<uint8_t>(row), static_cast<uint8_t>(variant.GetLong()));
		return m_gd->GetStringData()->GetCharacterTalkSound(static_cast<uint8_t>(row)) == variant.GetLong();
	default:
		break;
	}
	return false;
}

// Character rows are managed by the string editor.
bool CharacterSfxDataViewModel::DeleteRow(unsigned int /*row*/)
{
	return false;
}

bool CharacterSfxDataViewModel::AddRow(unsigned int /*row*/)
{
	return false;
}

bool CharacterSfxDataViewModel::SwapRows(unsigned int /*r1*/, unsigned int /*r2*/)
{
	return false;
}

void CharacterSfxDataViewModel::InitControl(wxDataViewCtrl* ctrl) const
{
	// Character
	ctrl->InsertColumn(0, new wxDataViewColumn(this->GetColumnHeader(0),
		new wxDataViewTextRenderer(GetColumnType(0)), 0, 200, wxALIGN_LEFT));
	// Sound
	ctrl->InsertColumn(1, new wxDataViewColumn(this->GetColumnHeader(1),
		new wxDataViewChoiceByIndexRenderer(GetColumnChoices(1)), 1, 200, wxALIGN_LEFT));
}
