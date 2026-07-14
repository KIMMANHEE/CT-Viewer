#pragma once

#include "VtkRenderView.h"
#include "DicomTypes.h"
#include "ViewEvents.h"

class IViewListener;

// The SDI view: hosts four VTK viewports in a 2x2 grid (Axial / Sagittal /
// Coronal / 3D). Layout toggles between 3-split (3D hidden) and 4-split.
// MFC sizes this view to the client area left after the docked panel, so the
// grid always fills the remaining space (기획서 §5). Also acts as the crosshair
// sink that syncs all planar views to a picked point.
class CViewportContainer : public CView, public ICrosshairSink
{
    DECLARE_DYNCREATE(CViewportContainer)

protected:
    CViewportContainer() noexcept;

public:
    void OnDraw(CDC* pDC) override;   // required by CView; VTK does the real drawing

    // Scan a directory into series, then load the largest one. Returns the
    // series list and the loaded index. False (with `error`) on failure.
    bool OpenDirectory(const CString& directory, std::vector<SeriesEntry>& seriesOut,
                       int& selectedIndex, DicomVolumeMeta& meta, CString& error);

    // Load a previously-scanned series by index.
    bool LoadSeriesIndex(int index, DicomVolumeMeta& meta, CString& error);

    // Route viewport events (measurements) to the main frame's UI.
    void SetViewListener(IViewListener* listener);

    // ICrosshairSink: sync every planar view to the picked world point.
    void OnCrosshairPicked(double x, double y, double z) override;

protected:
    CVtkRenderView m_views[4];
    int m_layout = 4;                 // 3 or 4 visible panels
    bool m_huMode = false;            // HU probe measurement mode
    bool m_crosshairMode = false;     // crosshair localize mode
    IViewListener* m_listener = nullptr;
    std::vector<SeriesEntry> m_seriesList;   // series found in the open directory

    bool ShowVolumeFromFiles(const std::vector<CString>& files,
                             DicomVolumeMeta& meta, CString& error);

    void LayoutViews();

    afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnViewLayout3();
    afx_msg void OnViewLayout4();
    afx_msg void OnUpdateViewLayout3(CCmdUI* pCmdUI);
    afx_msg void OnUpdateViewLayout4(CCmdUI* pCmdUI);
    afx_msg void OnMeasureLength();
    afx_msg void OnMeasureHu();
    afx_msg void OnUpdateMeasureHu(CCmdUI* pCmdUI);
    afx_msg void OnMeasureClear();
    afx_msg void OnViewCrosshair();
    afx_msg void OnUpdateViewCrosshair(CCmdUI* pCmdUI);

    DECLARE_MESSAGE_MAP()
};
