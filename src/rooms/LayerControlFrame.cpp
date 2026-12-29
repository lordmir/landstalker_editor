#include <rooms/LayerControlFrame.h>
#include <wx/statline.h>
#include <array>
#include <rooms/gpu/GLCanvasInputTypes.h>
#include <algorithm>
#include <cmath>

static const std::vector<std::string> LABELS = { "Background", "Foreground", "Sprites", "Heightmap" };

wxDEFINE_EVENT(EVT_ZOOM_CHANGE, wxCommandEvent);
wxDEFINE_EVENT(EVT_OPACITY_CHANGE, wxCommandEvent);

LayerControlFrame::LayerControlFrame(wxWindow* parent)
    : wxWindow(parent, wxID_ANY, wxDefaultPosition, { 220, 200 }),
      m_zoom_label(nullptr),
      m_zoom_slider(nullptr),
      m_zoom(1.0),
      m_opacities{ 0xFF, 0xFF, 0xFF, 0x80 },
      m_visibilities{ true, true, true, false },
      m_target(parent)
{
    wxBoxSizer* vboxsizer = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* hboxsizer = new wxBoxSizer(wxHORIZONTAL);
    this->SetSizer(vboxsizer);
    vboxsizer->Add(hboxsizer, 0, wxALL | wxEXPAND);

    auto zoom_label = new wxStaticText(this, wxID_ANY, _("Zoom"));
    m_zoom_slider = new wxSlider(this, 3000, 1, 0, ROOM_ZOOM_STEPS.size() - 1, wxDefaultPosition);
    m_zoom_label = new wxStaticText(this, wxID_ANY, _("100%"));
    auto line = new wxStaticLine(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLI_HORIZONTAL);
    m_zoom_slider->Bind(wxEVT_SLIDER, &LayerControlFrame::OnZoomValueChanged, this, 3000);

    hboxsizer->Add(zoom_label, 0, wxALL, 5);
    hboxsizer->Add(m_zoom_slider, 1, wxALIGN_CENTER_VERTICAL);
    hboxsizer->Add(m_zoom_label, 0, wxALL, 5);
    vboxsizer->Add(line, 0, wxALL | wxEXPAND, 5);

    wxFlexGridSizer* sizer = new wxFlexGridSizer(3, 0, 0);
    sizer->SetFlexibleDirection(wxHORIZONTAL);
    sizer->SetNonFlexibleGrowMode(wxFLEX_GROWMODE_SPECIFIED);
    sizer->AddGrowableCol(0, 1);
    sizer->AddGrowableCol(2, 1);
    vboxsizer->Add(sizer, 0, wxALL | wxEXPAND);


    for (int i = 0; i < static_cast<int>(LABELS.size()); ++i)
    {
        auto label = new wxStaticText(this, wxID_ANY, LABELS[i]);
        m_visible_ctrls.push_back(new wxCheckBox(this, i + 1000, ""));
        m_opacity_ctrls.push_back(new wxSlider(this, i + 2000, m_opacities[i], 0, 0xFF, wxDefaultPosition, { 80, -1 }, wxSL_HORIZONTAL));

        m_visible_ctrls.back()->SetValue(m_visibilities[i]);
        m_opacity_ctrls.back()->Enable(m_visibilities[i]);
        m_visible_ctrls.back()->Bind(wxEVT_CHECKBOX, &LayerControlFrame::OnVisibilityChecked, this, 1000 + i);
        m_opacity_ctrls.back()->Bind(wxEVT_SLIDER, &LayerControlFrame::OnOpacityChanged, this, 2000 + i);

        sizer->Add(label, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);
        sizer->Add(m_visible_ctrls.back(), 1, wxALL | wxALIGN_CENTER_HORIZONTAL | wxALIGN_CENTER_VERTICAL, 5);
        sizer->Add(m_opacity_ctrls.back(), 1, wxEXPAND);
    }
}

uint8_t LayerControlFrame::GetLayerOpacity(Layer layer) const
{
    return m_visibilities[layer] ? m_opacities[layer] : 0;
}

void LayerControlFrame::SetLayerOpacity(Layer layer, uint8_t opacity)
{
    if (m_opacities[layer] == opacity) return;
    m_opacities[layer] = opacity;
    m_opacity_ctrls[layer]->SetValue(opacity);
}

void LayerControlFrame::SetLayerVisible(Layer layer, bool visible)
{
    m_visibilities[layer] = visible;
    m_visible_ctrls[layer]->SetValue(visible);
    m_opacity_ctrls[layer]->Enable(visible && m_visible_ctrls[layer]->IsThisEnabled());
}

void LayerControlFrame::SetZoom(double zoom)
{
    const auto best = std::min_element(ROOM_ZOOM_STEPS.begin(), ROOM_ZOOM_STEPS.end(),
        [zoom](float a, float b) { return std::abs(zoom - a) < std::abs(zoom - b); });
    if (m_zoom == *best) return;
    m_zoom = *best;
    m_zoom_slider->SetValue(static_cast<int>(best - ROOM_ZOOM_STEPS.begin()));
    m_zoom_label->SetLabelText(wxString::Format("%d%%", static_cast<int>(100 * m_zoom)));
}

void LayerControlFrame::EnableControls(bool enabled)
{
    EnableZoom(enabled);
    EnableLayers(enabled);
}

void LayerControlFrame::EnableZoom(bool enabled)
{
    m_zoom_slider->Enable(enabled);
}

void LayerControlFrame::EnableLayers(bool enabled)
{
    for (std::size_t i = 0; i < m_opacity_ctrls.size(); ++i)
    {
        EnableLayer(static_cast<Layer>(i), enabled);
    }
}

void LayerControlFrame::EnableLayer(Layer layer, bool enabled)
{
    m_visible_ctrls[layer]->Enable(enabled);
    m_opacity_ctrls[layer]->Enable(enabled && m_visibilities[layer]);
}

void LayerControlFrame::OnZoomValueChanged(wxCommandEvent& /*evt*/)
{
    double new_zoom = ROOM_ZOOM_STEPS[std::clamp<int>(m_zoom_slider->GetValue(), 0, ROOM_ZOOM_STEPS.size() - 1)];
    if (new_zoom != m_zoom)
    {
        SetZoom(new_zoom);
        FireEvent(EVT_ZOOM_CHANGE);
    }
}

void LayerControlFrame::OnVisibilityChecked(wxCommandEvent& evt)
{
    int id = evt.GetId() - 1000;
    if ((id >= 0) && (id < static_cast<int>(m_visible_ctrls.size())))
    {
        bool new_visibility = m_visible_ctrls[id]->GetValue();
        if (m_visibilities[id] != new_visibility)
        {
            m_visibilities[id] = new_visibility;
            m_opacity_ctrls[id]->Enable(m_visibilities[id]);
            FireEvent(EVT_OPACITY_CHANGE, id);
        }
    }
}

void LayerControlFrame::OnOpacityChanged(wxCommandEvent& evt)
{
    int id = evt.GetId() - 2000;
    if ((id >= 0) && (id < static_cast<int>(m_opacity_ctrls.size())))
    {
        if (m_visible_ctrls[id]->GetValue() == true)
        {
            uint8_t new_opacity = m_opacity_ctrls[id]->GetValue();
            if (m_opacities[id] != new_opacity)
            {
                m_opacities[id] = new_opacity;
                FireEvent(EVT_OPACITY_CHANGE, id);
            }
        }
    }
}

void LayerControlFrame::FireEvent(const wxEventType& e, int userdata)
{
    wxCommandEvent evt(e);
    evt.SetInt(userdata);
    evt.SetEventObject(this);
    m_target->GetEventHandler()->ProcessEvent(evt);
}
