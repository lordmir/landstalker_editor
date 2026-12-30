#pragma once

#include <misc/BaseDataViewModel.h>
#include <misc/DataViewModelAssociate.h>

namespace RoomDialogRows
{
inline void Finish(wxDataViewCtrl* ctrl)
{
    for (unsigned int i = 0; i < ctrl->GetColumnCount(); ++i)
    {
        auto* renderer = ctrl->GetColumn(i)->GetRenderer();
        if (renderer && renderer->GetEditorCtrl()) renderer->FinishEditing();
    }
}

inline int Selected(wxDataViewCtrl* ctrl, BaseDataViewModel* model)
{
    const auto item = ctrl->GetSelection();
    if (!item.IsOk()) return -1;
    const unsigned row = model->GetRow(item);
    return row < model->GetRowCount() ? static_cast<int>(row) : -1;
}

inline void Select(wxDataViewCtrl* ctrl, BaseDataViewModel* model, int row)
{
    if (row < 0 || row >= static_cast<int>(model->GetRowCount()))
    {
        ctrl->UnselectAll();
        return;
    }
#ifdef __WXGTK__
    // A deferred EnsureVisible can run after the next deletion.
    ctrl->Select(model->GetItem(row));
    auto* path = gtk_tree_path_new_from_indices(row, -1);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(ctrl->GtkGetTreeView()), path, nullptr, FALSE);
    gtk_tree_path_free(path);
#else
    const auto item = model->GetItem(row);
    ctrl->SetCurrentItem(item);
    ctrl->EnsureVisible(item);
#endif
}
}
