#include <palettes/PaletteEditor.h>

#include <wx/dcclient.h>
#include <wx/dcmemory.h>
#include <wx/dcbuffer.h>
#include <wx/colordlg.h>
#include <numeric>
#include <algorithm>

wxBEGIN_EVENT_TABLE(PaletteEditor, wxWindow)
EVT_PAINT(PaletteEditor::OnPaint)
EVT_SIZE(PaletteEditor::OnSize)
EVT_LEFT_DOWN(PaletteEditor::OnMouseDown)
EVT_RIGHT_DOWN(PaletteEditor::OnMouseDown)
EVT_LEFT_DCLICK(PaletteEditor::OnDoubleClick)
EVT_MOTION(PaletteEditor::OnMouseMove)
EVT_LEAVE_WINDOW(PaletteEditor::OnMouseLeave)
EVT_ENTER_WINDOW(PaletteEditor::OnMouseEnter)
wxEND_EVENT_TABLE()

wxDEFINE_EVENT(EVT_PALETTE_CHANGE, wxCommandEvent);
wxDEFINE_EVENT(EVT_PALETTE_COLOUR_SELECT, wxCommandEvent);
wxDEFINE_EVENT(EVT_PALETTE_COLOUR_HOVER, wxCommandEvent);

PaletteEditor::PaletteEditor(wxWindow* parent)
	: wxWindow(parent, wxID_ANY),
	  m_gd(nullptr),
	  m_bpp(4),
	  m_pri_colour(1),
	  m_sec_colour(0),
	  m_hovered_colour(-1)
{
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	m_indicies.assign(16, 0);
	std::iota(m_indicies.begin(), m_indicies.end(), 0);
	InitialiseBrushes();
}

void PaletteEditor::SetGameData(std::shared_ptr<Landstalker::GameData> gd)
{
	if (m_gd != gd)
	{
		m_gd = gd;
		SelectPalette(std::shared_ptr<Landstalker::Palette>{});
	}
}

void PaletteEditor::SelectPalette(const std::string& name)
{
	const auto entry = m_gd ? m_gd->GetPalette(name) : nullptr;
	SelectPalette(entry ? entry->GetData() : nullptr);
}

void PaletteEditor::SelectPalette(std::shared_ptr<Landstalker::Palette> pal)
{
	m_selected_palette = pal;
	ValidateSelection();
}

void PaletteEditor::SetBitsPerPixel(uint8_t bpp)
{
	if (bpp >= 1 && bpp <= 4 && bpp != m_bpp)
	{
		m_bpp = bpp;
		SetColourIndicies({});
	}
}

void PaletteEditor::SetColourIndicies(const std::vector<uint8_t>& entries)
{
	m_indicies.resize(1U << m_bpp);
	std::iota(m_indicies.begin(), m_indicies.end(), 0);
	std::copy_n(entries.begin(), std::min(entries.size(), m_indicies.size()), m_indicies.begin());
	ValidateSelection();
}

// Pens use palette indices. Only the grid needs conversion from a tile pixel value.
bool PaletteEditor::IsSelectable(int colour) const
{
	return m_selected_palette && colour >= 0 && colour < 16 && m_selected_palette->ColourInRange(colour)
		&& std::find(m_indicies.begin(), m_indicies.end(), colour) != m_indicies.end();
}

void PaletteEditor::ValidateSelection()
{
	m_hovered_colour = -1;
	if (m_selected_palette)
	{
		auto first = std::find_if(m_indicies.begin(), m_indicies.end(), [this](int i) { return IsSelectable(i); });
		if (first != m_indicies.end())
		{
			if (!IsSelectable(m_sec_colour))
				SetSecondaryColour(*first);
			if (!IsSelectable(m_pri_colour))
				SetPrimaryColour(IsSelectable(m_indicies[1]) ? m_indicies[1] : *first);
		}
	}
	Refresh();
}

bool PaletteEditor::SetPrimaryColour(int colour, bool send_event)
{
	if (!IsSelectable(colour))
		return false;
	m_pri_colour = colour;
	Refresh();
	if (send_event)
		FireEvent(EVT_PALETTE_COLOUR_SELECT, "");
	return true;
}

int PaletteEditor::GetPrimaryColour() const
{
	return m_pri_colour;
}

bool PaletteEditor::SetSecondaryColour(int colour, bool send_event)
{
	if (!IsSelectable(colour))
		return false;
	m_sec_colour = colour;
	Refresh();
	if (send_event)
		FireEvent(EVT_PALETTE_COLOUR_SELECT, "");
	return true;
}

int PaletteEditor::GetSecondaryColour() const
{
	return m_sec_colour;
}

int PaletteEditor::GetHoveredColour() const
{
	return m_hovered_colour;
}

void PaletteEditor::OnDraw(wxDC& dc)
{
	int ctrlwidth, ctrlheight;
	this->GetClientSize(&ctrlwidth, &ctrlheight);
	dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_APPWORKSPACE)));
	dc.Clear();
	if (!m_selected_palette)
		return;
	dc.SetBackgroundMode(wxTRANSPARENT);
	wxFont font = dc.GetFont();
	dc.SetFont(font.MakeBold());

	auto draw_text_br = [&](const std::string& label, int x, int y, int w, int h)
	{
		int lblx = x + w;
		int lbly = y + h;
		auto extent = dc.GetTextExtent(label);
		lblx -= extent.GetWidth() + 2;
		lbly -= extent.GetHeight() + 1;
		dc.SetTextForeground(*wxWHITE);
		dc.DrawText(label, lblx - 1, lbly);
		dc.DrawText(label, lblx + 1, lbly);
		dc.DrawText(label, lblx, lbly - 1);
		dc.DrawText(label, lblx, lbly + 1);
		dc.SetTextForeground(*wxBLACK);
		dc.DrawText(label, lblx, lbly);
	};

	int sel_colour_box_width = std::max(16, std::min(ctrlwidth / 19, ctrlheight/2 - 1));

	dc.SetPen(*wxBLACK_PEN);
	dc.SetBrush(GetBrush(m_sec_colour));
	dc.DrawRectangle(0, 0, sel_colour_box_width * 3 + 1, sel_colour_box_width * 2 + 1);
	draw_text_br(std::to_string(m_sec_colour), 0, 0, sel_colour_box_width * 3 + 1, sel_colour_box_width * 2 + 1);
	dc.SetBrush(GetBrush(m_pri_colour));
	dc.DrawRectangle(sel_colour_box_width / 2, sel_colour_box_width / 2, 4 * sel_colour_box_width / 2 + 1, sel_colour_box_width + 1);
	draw_text_br(std::to_string(m_pri_colour), sel_colour_box_width / 2, sel_colour_box_width / 2, 4 * sel_colour_box_width / 2 + 1, sel_colour_box_width + 1);

	dc.SetBackgroundMode(wxTRANSPARENT);

	int w = sel_colour_box_width * 2;
	int h = sel_colour_box_width;
	if (m_bpp < 4)
	{
		h <<= 1;
	}
	if (m_bpp < 3)
	{
		w <<= (3 - m_bpp);
	}
	int x_begin = 3 * sel_colour_box_width;
	int x = x_begin;
	int y = 0;
	for (int i = 0; i < (1 << m_bpp); ++i)
	{
		const int colour = GetColour(i);
		dc.SetBrush(GetBrush(colour));
		dc.DrawRectangle(x, y, w + 1, h + 1);
		if (colour < 0)
		{
			dc.DrawLine(x, y + h + 1, x + w + 1, y);
		}
		else if (!m_selected_palette->ColourEditable(colour))
		{
			draw_text_br("L", x, y, w + 1, h + 1);
		}
		x += w;
		if (i == 7)
		{
			x = x_begin;
			y += h;
		}
	}
}

void PaletteEditor::OnPaint(wxPaintEvent& /*evt*/)
{
	wxBufferedPaintDC dc(this);
	this->PrepareDC(dc);
	this->OnDraw(dc);
}

void PaletteEditor::OnSize(wxSizeEvent& evt)
{
	Refresh(true);
	evt.Skip();
}

void PaletteEditor::OnMouseDown(wxMouseEvent& evt)
{
	int colour_selected = ConvertXYToColour(evt.GetPosition());
	if (colour_selected >= 0)
	{
		int* colour_to_update = nullptr;
		if (evt.GetButton() == wxMOUSE_BTN_LEFT)
		{
			colour_to_update = &m_pri_colour;
		}
		else if (evt.GetButton() == wxMOUSE_BTN_RIGHT)
		{
			colour_to_update = &m_sec_colour;
		}
		if (colour_to_update && *colour_to_update != colour_selected)
		{
			*colour_to_update = colour_selected;
			FireEvent(EVT_PALETTE_COLOUR_SELECT, "");
			Refresh();
		}
	}
	evt.Skip();
}

void PaletteEditor::OnDoubleClick(wxMouseEvent& evt)
{
	int colour_selected = ConvertXYToColour(evt.GetPosition());
	const auto palette = m_selected_palette;
	if (colour_selected >= 0 && palette && palette->ColourEditable(colour_selected))
	{
		wxColourData cd;
		uint16_t orig_colour = palette->getGenesisColour(colour_selected);
		cd.SetColour(palette->getBGRA(colour_selected));
		cd.SetChooseFull(true);
		for (int i = 0; i < 16 && palette->ColourInRange(i); ++i)
		{
			cd.SetCustomColour(i, palette->getBGRA(i));
		}
		wxColourDialog dlg(this, &cd);
		if (dlg.ShowModal() == wxID_OK)
		{
			const auto& colour = dlg.GetColourData().GetColour();
			auto result = Landstalker::Palette::Colour::CreateFromBGRA(colour.GetRGBA());
			if (palette == m_selected_palette && palette->ColourEditable(colour_selected) && result.GetGenesis() != orig_colour)
			{
				palette->setGenesisColour(colour_selected, result.GetGenesis());
				FireEvent(EVT_PALETTE_CHANGE, "");
				Refresh();
			}
		}
	}
	evt.Skip();
}

void PaletteEditor::OnMouseMove(wxMouseEvent& evt)
{
	OnHover(ConvertXYToColour(evt.GetPosition()));
}

void PaletteEditor::OnMouseLeave(wxMouseEvent& /*evt*/)
{
	OnHover(-1);
}

void PaletteEditor::OnMouseEnter(wxMouseEvent& evt)
{
	OnHover(ConvertXYToColour(evt.GetPosition()));
}

int PaletteEditor::ConvertXYToColour(const wxPoint& p) const
{
	if (!m_selected_palette || p.x < 0 || p.y < 0)
		return -1;
	int colour_selected = -1;
	int ctrlwidth, ctrlheight;
	this->GetClientSize(&ctrlwidth, &ctrlheight);
	int sel_colour_box_width = std::max(16, std::min(ctrlwidth / 19, ctrlheight / 2 - 1));

	if (p.x < 3 * sel_colour_box_width)
	{
		if ((p.x > sel_colour_box_width / 2) && (p.x < 5 * sel_colour_box_width / 2) &&
			(p.y > sel_colour_box_width / 2) && (p.y < 3 * sel_colour_box_width / 2))
		{
			return IsSelectable(m_pri_colour) ? m_pri_colour : -1;
		}
		else if ((p.x > 0) && (p.x < 3 * sel_colour_box_width) && (p.y > 0) && (p.y < sel_colour_box_width * 2))
		{
			return IsSelectable(m_sec_colour) ? m_sec_colour : -1;
		}
		return -1;
	}
	int x = (p.x - 3 * sel_colour_box_width) / (sel_colour_box_width * 2);
	int y = p.y / sel_colour_box_width;
	if ((x >= 0) && (x < 8) && (y >= 0) && (y < 2))
	{
		if (m_bpp < 4)
		{
			y = 0;
		}
		if (m_bpp < 3)
		{
			x /= (3 - m_bpp) * 2;
		}
		colour_selected = y * 8 + x;
	}
	if (colour_selected >= 0 && colour_selected < (1 << m_bpp))
	{
		return GetColour(colour_selected);
	}
	return -1;
}

wxBrush PaletteEditor::GetBrush(int index)
{
	if (!IsSelectable(index)) return *wxGREY_BRUSH;
	auto colour = m_selected_palette->getBGRA(index);
	if ((colour & 0xFF000000) == 0)
	{
		return *m_alpha_brush;
	}
	else
	{
		return wxBrush(wxColour(colour));
	}
}

void PaletteEditor::InitialiseBrushes()
{
	m_alpha_brush = std::make_unique<wxBrush>(*wxBLACK);
	m_stipple = std::make_unique<wxBitmap>(6, 6);
	std::unique_ptr<wxMemoryDC> imagememDC(new wxMemoryDC());
	imagememDC->SelectObject(*m_stipple);
	imagememDC->SetBackground(*wxGREY_BRUSH);
	imagememDC->Clear();
	imagememDC->SetBrush(*wxLIGHT_GREY_BRUSH);
	imagememDC->SetPen(*wxTRANSPARENT_PEN);
	imagememDC->DrawRectangle(0, 0, 3, 3);
	imagememDC->DrawRectangle(3, 3, 5, 5);
	imagememDC->SelectObject(wxNullBitmap);
	m_alpha_brush->SetStyle(wxBRUSHSTYLE_STIPPLE_MASK);
	m_alpha_brush->SetStipple(*m_stipple);
}

void PaletteEditor::FireEvent(const wxEventType& e, const std::string& data)
{
	wxCommandEvent evt(e);
	evt.SetString(data);
	evt.SetClientData(this);
	wxPostEvent(this->GetParent(), evt);
}

void PaletteEditor::OnHover(int colour)
{
	if (colour != m_hovered_colour)
	{
		m_hovered_colour = colour;
		FireEvent(EVT_PALETTE_COLOUR_HOVER, "");
	}
}

int PaletteEditor::GetColour(int index) const
{
	if (index >= 0 && index < static_cast<int>(m_indicies.size()))
	{
		return IsSelectable(m_indicies[index]) ? m_indicies[index] : -1;
	}
	return -1;
}
