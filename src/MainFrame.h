#pragma once

#include "LeftPanel.h"

// Main frame: dark-themed shell hosting the docked patient/series panel, the
// menu bar, the status bar, and (as the SDI view) the 2x2 viewport container.
class CMainFrame : public CFrameWndEx
{
    DECLARE_DYNCREATE(CMainFrame)

public:
    CMainFrame() noexcept;

    BOOL PreCreateWindow(CREATESTRUCT& cs) override;

protected:
    CMFCMenuBar   m_wndMenuBar;
    CMFCStatusBar m_wndStatusBar;
    CLeftPanel    m_wndLeftPanel;

    afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnViewPatientPanel();
    afx_msg void OnUpdateViewPatientPanel(CCmdUI* pCmdUI);
    afx_msg void OnFileOpenDicom();

    DECLARE_MESSAGE_MAP()
};
