#ifndef _LAYER_CONTROL_FRAME_H_
#define _LAYER_CONTROL_FRAME_H_

#include <wx/wx.h>
#include <array>
#include <vector>
#include <cstdint>

class LayerControlFrame : public wxWindow
{
public:
	enum Layer
	{
		BG,
		FG,
		SPRITES,
		HM
	};

	LayerControlFrame(wxWindow* parent);

	uint8_t GetLayerOpacity(Layer layer) const;
	void SetLayerOpacity(Layer layer, uint8_t opacity);
	void SetLayerVisible(Layer layer, bool visible);
	double GetZoom() const { return m_zoom; }
	void SetZoom(double zoom);

	void EnableControls(bool enabled);
	void EnableZoom(bool enabled);
	void EnableLayers(bool enabled);
	void EnableLayer(Layer layer, bool enabled);

private:
	void OnZoomValueChanged(wxCommandEvent& evt);
	void OnVisibilityChecked(wxCommandEvent& evt);
	void OnOpacityChanged(wxCommandEvent& evt);
	void FireEvent(const wxEventType& e, int userdata = 0);

	std::vector<wxCheckBox*> m_visible_ctrls;
	std::vector<wxSlider*> m_opacity_ctrls;
	wxStaticText* m_zoom_label;
	wxSlider* m_zoom_slider;

	double m_zoom;
	std::array<uint8_t, 4> m_opacities;
	std::array<bool, 4> m_visibilities;
	wxWindow* m_target;
};

wxDECLARE_EVENT(EVT_ZOOM_CHANGE, wxCommandEvent);
wxDECLARE_EVENT(EVT_OPACITY_CHANGE, wxCommandEvent);

#endif // _LAYER_CONTROL_FRAME_H_
