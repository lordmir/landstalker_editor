#ifndef _DATA_VIEW_CTRL_PALETTE_RENDERER_H_
#define _DATA_VIEW_CTRL_PALETTE_RENDERER_H_

#include <wx/dataview.h>
#include <wx/colordlg.h>
#include <landstalker/main/DataTypes.h>

class DataViewCtrlPaletteRenderer : public wxDataViewCustomRenderer
{
public:
    DataViewCtrlPaletteRenderer(wxWindow* owner, wxDataViewCellMode mode);

    virtual bool Render(wxRect rect, wxDC* dc, int state) override;

    virtual bool ActivateCell(const wxRect& cell, wxDataViewModel* model, const wxDataViewItem& item,
        unsigned int col, const wxMouseEvent* evt) override;

    virtual wxSize GetSize() const override;

    int GetTotalWidth(int num_elems) const;

    int HitColour(int x, int count) const;

    virtual bool SetValue(const wxVariant& value) override;

    bool GetValue(wxVariant& value) const override;

    int GetCursorPosition(int count) const;
    void SetCursorPosition(int pos, int count);

    static const int SWATCH_HEIGHT = 30;
    static const int SWATCH_WIDTH = 45;
    static const int SWATCH_SEPARATION = 2;

private:
    Landstalker::PaletteEntry* m_pal;
    wxWindow* m_owner;
    int m_cursor;
};

#endif // _DATA_VIEW_CTRL_PALETTE_RENDERER_H_