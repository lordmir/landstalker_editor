#ifndef _TILESET_IMPORT_DIALOG_H_
#define _TILESET_IMPORT_DIALOG_H_

#include <wx/wx.h>
#include <landstalker/main/GameData.h>
#include <tileset/IndexedTilesetImport.h>

class wxSpinCtrl;

class TilesetImportDialog : public wxDialog
{
public:
	// Returns the palette to display after import, or null on cancellation or failure.
	static std::shared_ptr<Landstalker::PaletteEntry> Import(wxWindow* parent,
		Landstalker::GameData& game, Landstalker::Tileset& tiles,
		Landstalker::PalettePreferences& preferences, std::shared_ptr<Landstalker::PaletteEntry> current,
		bool animated = false);

	// Preview a complete image and choose the palette without changing tile data.
	static std::shared_ptr<Landstalker::PaletteEntry> ConfirmMap(wxWindow* parent,
		Landstalker::GameData& game, const Landstalker::ImageBuffer::IndexedImage& image,
		const Landstalker::Tileset& tiles, Landstalker::TilesetEntry& entry,
		std::shared_ptr<Landstalker::PaletteEntry> current, size_t encodedSize);

private:
	using Image = IndexedTilesetImport::Image;
	using Colours = IndexedTilesetImport::Colours;
	enum Action { Keep, Replace, Create };

	TilesetImportDialog(wxWindow* parent, Landstalker::GameData& game, const Image& image,
		const Landstalker::Tileset& tiles, int count, bool fixedCount,
		std::shared_ptr<Landstalker::PaletteEntry> current, const wxString& mapSummary = {});
	std::shared_ptr<Landstalker::PaletteEntry> ConfirmPalette(Landstalker::GameData& game,
		Landstalker::PalettePreferences& preferences);
	void RebuildPreview();
	int ChooseZoom() const;
	wxBitmap MakeSheetBitmap(const Colours& pal, int zoom) const;
	wxBitmap MakeSwatchBitmap(const Colours& pal) const;

	const Image& m_image;
	const Landstalker::Tileset& m_tiles;
	std::vector<std::shared_ptr<Landstalker::PaletteEntry>> m_palettes;
	int m_tile_w;
	int m_tile_h;
	int m_bpp;
	bool m_updating = false;

	wxSpinCtrl* m_count = nullptr;
	wxChoice* m_action = nullptr;
	wxChoice* m_target = nullptr;
	wxTextCtrl* m_name = nullptr;
	wxStaticText* m_info = nullptr;
	wxScrolledWindow* m_preview_scroll = nullptr;
	wxStaticBitmap* m_preview_bmp = nullptr;
	wxStaticBitmap* m_sel_swatch = nullptr;
};

#endif // _TILESET_IMPORT_DIALOG_H_
