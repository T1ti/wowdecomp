#ifndef TOOLS_WOWEDITAPP_STDAFX_H
#define TOOLS_WOWEDITAPP_STDAFX_H

// WowEdit application: MFC headers, included first by every file of the application (MFC must come before
// <windows.h>).
//
// The application talks to the engine only through the editor core (WowEdit/Source/App), whose headers stay free of
// engine types: MFC's own CRect, CPoint, CMap and CEvent would collide with the engine's Tempest and WorldClient
// classes of the same names in one translation unit.

// The project builds with WIN32_LEAN_AND_MEAN, which MFC does not support.
#undef WIN32_LEAN_AND_MEAN

#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#include <afxwin.h>
#include <afxext.h>
#include <afxcmn.h>
#include <afxpriv.h>

#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#endif
