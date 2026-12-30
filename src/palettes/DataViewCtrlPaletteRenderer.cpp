#include <palettes/DataViewCtrlPaletteRenderer.h>

#include <wx/dc.h>
#include <algorithm>
#include <palettes/DataViewCtrlPaletteModel.h>
#include <wx/wx.h>

DataViewCtrlPaletteRenderer::DataViewCtrlPaletteRenderer(wxWindow* owner, wxDataViewCellMode mode)
    : wxDataViewCustomRenderer("void*", mode, wxALIGN_LEFT),
    m_pal(nullptr),
    m_owner(owner),
    m_cursor(0)
{
}

bool DataViewCtrlPaletteRenderer::Render(wxRect rect, wxDC* dc, int state)
{
    const bool active = (state & wxDATAVIEW_CELL_SELECTED) != 0;
    if (m_pal && m_pal->GetData())
    {
        const auto palette = m_pal->GetData();
        const int palette_size = palette->GetSize();
        const int sel = GetCursorPosition(palette_size);

        const wxSize sz = wxSize(SWATCH_WIDTH, SWATCH_HEIGHT - SWATCH_SEPARATION);
        wxRect r = wxRect(rect.GetPosition(), sz);
        r.y += SWATCH_SEPARATION / 2;
        wxRect sel_r = wxRect(r).Deflate(1);

        for (int i = 0; i < palette_size; ++i)
        {
            bool selected = active && i == sel;
            dc->SetPen(selected ? *wxRED_PEN : *wxBLACK_PEN);
            dc->SetBrush(wxColor(palette->GetNthUnlockedColour(i).GetBGR(false)));
            dc->DrawRectangle(r);
            if (selected)
            {
                dc->SetBrush(*wxTRANSPARENT_BRUSH);
                dc->SetPen(*wxWHITE_PEN);
                dc->DrawRectangle(sel_r);
            }
            sel_r.x += r.GetWidth() + SWATCH_SEPARATION;
            r.x += r.GetWidth() + SWATCH_SEPARATION;
        }
    }
    return true;
}

wxSize DataViewCtrlPaletteRenderer::GetSize() const
{
    return wxSize(GetTotalWidth(m_pal && m_pal->GetData() ? m_pal->GetData()->GetSize() : 0), SWATCH_HEIGHT);
}

int DataViewCtrlPaletteRenderer::GetTotalWidth(int count) const
{
    return (SWATCH_WIDTH + SWATCH_SEPARATION) * std::max(1, count) - SWATCH_SEPARATION;
}

int DataViewCtrlPaletteRenderer::HitColour(int x, int count) const
{
    const int pitch = SWATCH_WIDTH + SWATCH_SEPARATION;
    return x >= 0 && x % pitch < SWATCH_WIDTH && x / pitch < count ? x / pitch : -1;
}

bool DataViewCtrlPaletteRenderer::SetValue(const wxVariant& value)
{
    m_pal = value.IsType("void*") ? static_cast<Landstalker::PaletteEntry*>(value.GetVoidPtr()) : nullptr;
    return m_pal != nullptr;
}

bool DataViewCtrlPaletteRenderer::GetValue(wxVariant& value) const
{
    value = static_cast<void*>(m_pal);
    return m_pal != nullptr;
}

int DataViewCtrlPaletteRenderer::GetCursorPosition(int count) const
{
    return std::min(m_cursor, count - 1);
}

void DataViewCtrlPaletteRenderer::SetCursorPosition(int pos, int count)
{
    m_cursor = std::max(0, std::min(pos, count - 1));
}

bool DataViewCtrlPaletteRenderer::ActivateCell(const wxRect&, wxDataViewModel* model,
    const wxDataViewItem& item, unsigned int col, const wxMouseEvent* evt)
{
    // One renderer paints every row. Resolve the activated item independently of the last paint.
    auto* rows = dynamic_cast<DataViewCtrlPaletteModel*>(model);
    if (!rows || !item.IsOk() || (evt && !evt->LeftDown()))
        return false;
    const auto entry = rows->GetPaletteEntry(rows->GetRow(item));
    if (!entry || !entry->GetData())
        return false;
    const auto palette = entry->GetData();
    const int palette_size = palette->GetSize();
    const int pos = evt ? HitColour(evt->GetX(), palette_size) : GetCursorPosition(palette_size);
    if (pos < 0)
        return false;
    m_cursor = pos;
    wxColourData data;
    data.SetChooseFull(true);
    for (int i = 0; i < std::min<int>(16, palette_size); i++)
    {
        data.SetCustomColour(i, wxColor(palette->GetNthUnlockedColour(i).GetBGR(false)));
    }
    data.SetColour(wxColor(palette->GetNthUnlockedColour(pos).GetBGR(false)));
    wxColourDialog dialog(m_owner, &data);
    if (dialog.ShowModal() == wxID_OK)
    {
        const auto& colour = dialog.GetColourData().GetColour();
        auto result = Landstalker::Palette::Colour::CreateFromBGRA(colour.GetRGBA());
        if (pos < palette->GetSize() && palette->GetNthUnlockedColour(pos).GetGenesis() != result.GetGenesis())
        {
            palette->SetNthUnlockedGenesisColour(pos, result.GetGenesis());
            return model->ValueChanged(item, col);
        }
    }
    return false;
}
