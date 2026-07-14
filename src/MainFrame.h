#pragma once

#include "LeftPanel.h"
#include "MeasurePanel.h"
#include "ViewEvents.h"

// Main frame: dark-themed shell hosting the docked patient/series panel, the
// menu bar, the status bar, and (as the SDI view) the 2x2 viewport container.
// Implements IViewListener so viewports can report measurements to the UI.
class CMainFrame : public CFrameWndEx, public IViewListener
{
    DECLARE_DYNCREATE(CMainFrame)

public:
    CMainFrame() noexcept;

    BOOL PreCreateWindow(CREATESTRUCT& cs) override;

    // IViewListener
    void OnMeasurementAdded(const MeasurementInfo& m) override;
    void OnMeasurementsCleared() override;
    void OnCursorReadout(const CursorReadout& r) override;

protected:
    CMFCMenuBar   m_wndMenuBar;
    CMFCToolBar   m_wndToolBar;
    CMFCStatusBar m_wndStatusBar;
    CLeftPanel    m_wndLeftPanel;
    CMeasurePanel m_wndMeasurePanel;

    afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnViewPatientPanel();
    afx_msg void OnUpdateViewPatientPanel(CCmdUI* pCmdUI);
    afx_msg void OnFileOpenDicom();
    afx_msg LRESULT OnSeriesSelected(WPARAM wParam, LPARAM lParam);

    void UpdatePatientPanel(const DicomVolumeMeta& meta);

    DECLARE_MESSAGE_MAP()
};
