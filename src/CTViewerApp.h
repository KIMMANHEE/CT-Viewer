#pragma once

#ifndef __AFXWIN_H__
    #error "include 'pch.h' before including this file for PCH"
#endif

// Application object for the CT DICOM Viewer.
// CWinAppEx gives us the visual-manager / docking-pane infrastructure used by
// the dark-themed shell (menu bar, dockable left panel, status bar).
class CCTViewerApp : public CWinAppEx
{
public:
    CCTViewerApp() noexcept;

    BOOL InitInstance() override;
    int  ExitInstance() override;

    DECLARE_MESSAGE_MAP()
    afx_msg void OnAppAbout();
    afx_msg void OnFileOpenDicom();
};

extern CCTViewerApp theApp;
