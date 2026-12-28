#include <text/StringDataViewModel.h>
#include <wx/settings.h>

StringDataViewModel::StringDataViewModel(Landstalker::StringData::Type type, std::shared_ptr<Landstalker::StringData> sd)
	: wxDataViewVirtualListModel(sd->GetStringCount(type)),
      m_type(type),
      m_sd(sd)
{
}

unsigned int StringDataViewModel::GetColumnCount() const
{
    if (m_type == Landstalker::StringData::Type::INTRO)
    {
        return 8;
    }
    else if (m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        return 4;
    }
    return 2;
}

unsigned int StringDataViewModel::GetRowCount() const
{
    return m_sd->GetStringCount(m_type);
}

std::string StringDataViewModel::GetColumnHeader(unsigned int col) const
{
    if (col == 0)
    {
        return "#";
    }
    else if (m_type == Landstalker::StringData::Type::INTRO)
    {
        switch (col)
        {
        case 1:
            return "Display Time";
        case 2:
            return "Line 1 X";
        case 3:
            return "Line 1 Y";
        case 4:
            return "Line 2 X";
        case 5:
            return "Line 2 Y";
        case 6:
            return "Line 1";
        default:
            return "Line 2";
        }
    }
    else if (m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        switch (col)
        {
        case 1:
            return "Column";
        case 2:
            return "Height";
        default:
            return "String";
        }
    }
    else
    {
        return "String";
    }
}

wxString StringDataViewModel::GetColumnType(unsigned int col) const
{
    if (col == 0)
    {
        return "long";
    }
    else if (m_type == Landstalker::StringData::Type::INTRO && col < 6)
    {
        return "long";
    }
    else if (m_type == Landstalker::StringData::Type::END_CREDITS && col < 3)
    {
        return "long";
    }
    return "string";
}

void StringDataViewModel::GetValueByRow(wxVariant& variant, unsigned int row, unsigned int col) const
{
    if (row >= GetRowCount() || col >= GetColumnCount())
    {
        variant.MakeNull();
        return;
    }
    if (col == 0)
    {
        variant = static_cast<long>(row);
    }
    else if(m_type == Landstalker::StringData::Type::INTRO)
    {
        switch (col)
        {
        case 1:
            variant = static_cast<long>(m_sd->GetIntroString(row).GetDisplayTime());
            break;
        case 2:
            variant = static_cast<long>(m_sd->GetIntroString(row).GetLine1X());
            break;
        case 3:
            variant = static_cast<long>(m_sd->GetIntroString(row).GetLine1Y());
            break;
        case 4:
            variant = static_cast<long>(m_sd->GetIntroString(row).GetLine2X());
            break;
        case 5:
            variant = static_cast<long>(m_sd->GetIntroString(row).GetLine2Y());
            break;
        case 6:
            variant = m_sd->GetIntroString(row).GetLine(0);
            break;
        default:
            variant = m_sd->GetIntroString(row).GetLine(1);
            break;
        }
    }
    else if (m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        switch (col)
        {
        case 1:
            variant = static_cast<long>(m_sd->GetEndCreditString(row).GetColumn());
            break;
        case 2:
            variant = static_cast<long>(m_sd->GetEndCreditString(row).GetHeight());
            break;
        default:
            variant = m_sd->GetEndCreditString(row).Str();
            break;
        }
    }
    else
    {
        variant = m_sd->GetString(m_type, row);
    }
}

bool StringDataViewModel::GetAttrByRow(unsigned int row, unsigned int col, wxDataViewItemAttr& attr) const
{
    if (row >= GetRowCount() || col >= GetColumnCount()) return false;
    if (col == 0)
    {
        attr.SetBold(true);
        return true;
    }
    // The "unchanged" colour was hardcoded to wxBLACK, which is illegible against a dark theme's
    // own (dark) cell background - wxSYS_COLOUR_WINDOWTEXT is the system's actual default text
    // colour, correct in both light and dark mode. The "changed" wxRED highlight is left as-is
    // (readable against both).
    const wxColour unchanged_colour = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    if (m_type == Landstalker::StringData::Type::INTRO)
    {
        const auto& olds = m_sd->GetOrigIntroString(row);
        const auto& news = m_sd->GetIntroString(row);
        switch (col)
        {
        case 1:
            attr.SetColour((olds.GetDisplayTime() != news.GetDisplayTime()) ? *wxRED : unchanged_colour);
            break;
        case 2:
            attr.SetColour((olds.GetLine1X() != news.GetLine1X()) ? *wxRED : unchanged_colour);
            break;
        case 3:
            attr.SetColour((olds.GetLine1Y() != news.GetLine1Y()) ? *wxRED : unchanged_colour);
            break;
        case 4:
            attr.SetColour((olds.GetLine2X() != news.GetLine2X()) ? *wxRED : unchanged_colour);
            break;
        case 5:
            attr.SetColour((olds.GetLine2Y() != news.GetLine2Y()) ? *wxRED : unchanged_colour);
            break;
        case 6:
            attr.SetColour((olds.GetLine(0) != news.GetLine(0)) ? *wxRED : unchanged_colour);
            break;
        default:
            attr.SetColour((olds.GetLine(1) != news.GetLine(1)) ? *wxRED : unchanged_colour);
            break;
        }
    }
    else if (m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        const auto& olds = m_sd->GetOrigEndCreditString(row);
        const auto& news = m_sd->GetEndCreditString(row);
        switch (col)
        {
        case 1:
            attr.SetColour((olds.GetColumn() != news.GetColumn()) ? *wxRED : unchanged_colour);
            break;
        case 2:
            attr.SetColour((olds.GetHeight() != news.GetHeight()) ? *wxRED : unchanged_colour);
            break;
        default:
            attr.SetColour((olds.Str() != news.Str()) ? *wxRED : unchanged_colour);
            break;
        }
    }
    else
    {
        attr.SetColour(m_sd->HasStringChanged(m_type, row) ? *wxRED : unchanged_colour);
    }
    return true;
}

bool StringDataViewModel::SetValueByRow(const wxVariant& variant, unsigned int row, unsigned int col)
{
    if (row >= GetRowCount() || col == 0 || col >= GetColumnCount() ||
        variant.GetType() != GetColumnType(col)) return false;
    if (variant.IsType("long"))
    {
        const long value = variant.GetLong();
        if (m_type == Landstalker::StringData::Type::INTRO ?
            (value < 0 || value > 65535) : (value < -128 || value > 127)) return false;
    }
    else if (m_type == Landstalker::StringData::Type::INTRO && variant.GetString().length() > 16)
    {
        return false;
    }
    if (m_type == Landstalker::StringData::Type::INTRO)
    {
        Landstalker::IntroString news = m_sd->GetIntroString(row);
        switch (col)
        {
        case 1:
            news.SetDisplayTime(static_cast<uint16_t>(variant.GetLong()));
            break;
        case 2:
            news.SetLine1X(static_cast<uint16_t>(variant.GetLong()));
            break;
        case 3:
            news.SetLine1Y(static_cast<uint16_t>(variant.GetLong()));
            break;
        case 4:
            news.SetLine2X(static_cast<uint16_t>(variant.GetLong()));
            break;
        case 5:
            news.SetLine2Y(static_cast<uint16_t>(variant.GetLong()));
            break;
        case 6:
            news.SetLine(0, variant.GetString().ToStdWstring());
            break;
        default:
            news.SetLine(1, variant.GetString().ToStdWstring());
            break;
        }
        m_sd->SetIntroString(row, news);
    }
    else if (m_type == Landstalker::StringData::Type::END_CREDITS)
    {
        Landstalker::EndCreditString news = m_sd->GetEndCreditString(row);
        switch (col)
        {
        case 1:
            news.SetColumn(static_cast<int8_t>(variant.GetLong()));
            break;
        case 2:
            news.SetHeight(static_cast<int8_t>(variant.GetLong()));
            break;
        default:
            news.SetStr(variant.GetString().ToStdWstring());
            break;
        }
        // The ROM reader stops at FF FF, so this pair would hide all subsequent rows.
        if (news.GetHeight() == -1 && news.GetColumn() == -1) return false;
        if (news.GetHeight() != -1 && news.GetColumn() >= 0 && news.Str().empty()) return false;
        m_sd->SetEndCreditString(row, news);
    }
    else
    {
        m_sd->SetString(m_type, row, variant.GetString().ToStdWstring());
    }
    return true;
}

bool StringDataViewModel::CanResize() const
{
    return m_type != Landstalker::StringData::Type::DEFAULT_NAME &&
           m_type != Landstalker::StringData::Type::SYSTEM;
}

bool StringDataViewModel::DeleteRow(unsigned int row)
{
    if (CanResize() && row < GetRowCount())
    {
        m_sd->DeleteString(m_type, row);
        RowDeleted(row);
        return true;
    }
    return false;
}

bool StringDataViewModel::AddRow(unsigned int row)
{
    if (CanResize() && row <= GetRowCount())
    {
        m_sd->InsertString(m_type, row, L"");
        // A zero column encodes a single glyph and cannot hold a blank line.
        if (m_type == Landstalker::StringData::Type::END_CREDITS)
            m_sd->SetEndCreditString(row, Landstalker::EndCreditString());
        RowInserted(row);
        return true;
    }
    return false;
}

bool StringDataViewModel::SwapRows(unsigned int r1, unsigned int r2)
{
    if (r1 < m_sd->GetStringCount(m_type) && r2 < m_sd->GetStringCount(m_type) && r1 != r2)
    {
        m_sd->SwapStrings(m_type, r1, r2);
        RowChanged(r1);
        RowChanged(r2);
        return true;
    }
    return false;
}
