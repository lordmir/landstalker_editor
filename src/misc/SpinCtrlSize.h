#ifndef _SPIN_CTRL_SIZE_H_
#define _SPIN_CTRL_SIZE_H_

#include <wx/gdicmn.h>

// GTK's native spin buttons need more horizontal room than their Windows
// equivalents. Preserve the existing layout elsewhere while ensuring the
// button column isn't clipped by controls with an explicit width.
inline wxSize SpinCtrlSize(int width)
{
#ifdef __WXGTK__
	width += 30;
#endif
	return wxSize(width, -1);
}

#endif // _SPIN_CTRL_SIZE_H_
