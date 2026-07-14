#include "pch.h"
#include "MainFrame.h"
#include "ViewportContainer.h"
#include "DicomTypes.h"
#include "Resource.h"
#include "Theme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWndEx)

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWndEx)
    ON_WM_CREATE()
    ON_COMMAND(ID_VIEW_PATIENTPANEL, &CMainFrame::OnViewPatientPanel)
    ON_UPDATE_COMMAND_UI(ID_VIEW_PATIENTPANEL, &CMainFrame::OnUpdateViewPatientPanel)
    ON_COMMAND(ID_FILE_OPEN_DICOM, &CMainFrame::OnFileOpenDicom)
    ON_MESSAGE(WM_APP_SERIES_SELECTED, &CMainFrame::OnSeriesSelected)
END_MESSAGE_MAP()

// Status-bar panes (기획서 §5). The first is the stretchy message pane.
static UINT s_indicators[] =
{
    ID_SEPARATOR,
    ID_INDICATOR_POS,
    ID_INDICATOR_HU,
    ID_INDICATOR_ZOOM,
    ID_INDICATOR_WLWW,
    ID_INDICATOR_MODE,
};

CMainFrame::CMainFrame() noexcept = default;

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs)
{
    if (!CFrameWndEx::PreCreateWindow(cs))
        return FALSE;
    return TRUE;
}

int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CFrameWndEx::OnCreate(lpCreateStruct) == -1)
        return -1;

    // Dark visual manager to approximate the mockup tone.
    CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerOffice2007));
    CMFCVisualManagerOffice2007::SetStyle(CMFCVisualManagerOffice2007::Office2007_ObsidianBlack);

    // --- Menu bar ---
    if (!m_wndMenuBar.Create(this))
    {
        TRACE0("Failed to create menu bar\n");
        return -1;
    }
    m_wndMenuBar.SetPaneStyle(
        m_wndMenuBar.GetPaneStyle() | CBRS_SIZE_DYNAMIC | CBRS_TOOLTIPS | CBRS_FLYBY);
    m_wndMenuBar.EnableDocking(CBRS_ALIGN_ANY);

    // --- Toolbar (text buttons; dark via the visual manager, no bitmap asset) ---
    if (!m_wndToolBar.CreateEx(this, TBSTYLE_FLAT,
            WS_CHILD | WS_VISIBLE | CBRS_TOP | CBRS_GRIPPER |
            CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC))
    {
        TRACE0("Failed to create toolbar\n");
        return -1;
    }
    {
        struct TBItem { UINT id; LPCTSTR text; };
        const TBItem toolbarItems[] = {
            { ID_FILE_OPEN_DICOM, _T("Open") },
            { 0, nullptr },                        // separator
            { ID_VIEW_LAYOUT_3, _T("3-Split") },
            { ID_VIEW_LAYOUT_4, _T("4-Split") },
            { ID_VIEW_CROSSHAIR, _T("Crosshair") },
            { 0, nullptr },
            { ID_MEASURE_LENGTH, _T("Length") },
            { ID_MEASURE_HU, _T("HU") },
            { ID_MEASURE_CLEAR, _T("Clear") },
        };
        for (const auto& it : toolbarItems)
        {
            if (it.id == 0)
            {
                m_wndToolBar.InsertSeparator();
                continue;
            }
            CMFCToolBarButton button(it.id, -1, it.text);
            button.m_bText = TRUE;      // text-only button
            button.m_bImage = FALSE;
            m_wndToolBar.InsertButton(button);
        }
    }
    m_wndToolBar.SetPaneStyle(m_wndToolBar.GetPaneStyle() | CBRS_TOOLTIPS | CBRS_FLYBY);
    m_wndToolBar.EnableDocking(CBRS_ALIGN_ANY);

    // --- Status bar ---
    if (!m_wndStatusBar.Create(this) ||
        !m_wndStatusBar.SetIndicators(s_indicators, _countof(s_indicators)))
    {
        TRACE0("Failed to create status bar\n");
        return -1;
    }
    // Give the info panes a sensible fixed width and initial text.
    struct { UINT id; LPCTSTR text; int cx; } panes[] = {
        { ID_INDICATOR_POS,  _T("X:--- Y:---"), 110 },
        { ID_INDICATOR_HU,   _T("HU:----"),      80 },
        { ID_INDICATOR_ZOOM, _T("Zoom:100%"),    90 },
        { ID_INDICATOR_WLWW, _T("WL:-- WW:--"), 120 },
        { ID_INDICATOR_MODE, _T("Mode: Pan"),   100 },
    };
    for (auto& p : panes)
    {
        int idx = m_wndStatusBar.CommandToIndex(p.id);
        if (idx >= 0)
        {
            m_wndStatusBar.SetPaneInfo(idx, p.id, SBPS_NORMAL, p.cx);
            m_wndStatusBar.SetPaneText(idx, p.text);
        }
    }

    // --- Docking + left patient/series panel ---
    CDockingManager::SetDockingMode(DT_SMART);
    EnableAutoHidePanes(CBRS_ALIGN_ANY);
    EnableDocking(CBRS_ALIGN_ANY);
    DockPane(&m_wndMenuBar);
    DockPane(&m_wndToolBar);

    if (!m_wndLeftPanel.Create(_T("Patient / Series"), this, CRect(0, 0, 260, 400),
                               TRUE, ID_VIEW_PATIENTPANEL,
                               WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN |
                               CBRS_LEFT | CBRS_FLOAT_MULTI))
    {
        TRACE0("Failed to create left panel\n");
        return -1;
    }
    m_wndLeftPanel.EnableDocking(CBRS_ALIGN_ANY);
    DockPane(&m_wndLeftPanel);

    if (!m_wndMeasurePanel.Create(_T("Measurements"), this, CRect(0, 0, 240, 400),
                                  TRUE, ID_VIEW_MEASUREPANEL,
                                  WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN |
                                  CBRS_RIGHT | CBRS_FLOAT_MULTI))
    {
        TRACE0("Failed to create measurements panel\n");
        return -1;
    }
    m_wndMeasurePanel.EnableDocking(CBRS_ALIGN_ANY);
    DockPane(&m_wndMeasurePanel);

    return 0;
}

void CMainFrame::OnMeasurementAdded(const MeasurementInfo& m)
{
    m_wndMeasurePanel.AddMeasurement(m);
}

void CMainFrame::OnMeasurementsCleared()
{
    m_wndMeasurePanel.Clear();
}

void CMainFrame::OnCursorReadout(const CursorReadout& r)
{
    auto setPane = [this](UINT id, const CString& text) {
        const int idx = m_wndStatusBar.CommandToIndex(id);
        if (idx >= 0)
            m_wndStatusBar.SetPaneText(idx, text);
    };

    CString pos, hu, zoom, wlww;
    if (r.valid)
    {
        pos.Format(_T("X:%d Y:%d"), r.ix, r.iy);
        hu.Format(_T("HU:%.0f"), r.hu);
    }
    else
    {
        pos = _T("X:--- Y:---");
        hu = _T("HU:----");
    }
    zoom.Format(_T("Zoom:%.0f%%"), r.zoomPercent);
    wlww.Format(_T("WL:%.0f WW:%.0f"), r.wl, r.ww);

    setPane(ID_INDICATOR_POS, pos);
    setPane(ID_INDICATOR_HU, hu);
    setPane(ID_INDICATOR_ZOOM, zoom);
    setPane(ID_INDICATOR_WLWW, wlww);
}

void CMainFrame::OnViewPatientPanel()
{
    m_wndLeftPanel.ShowPane(!m_wndLeftPanel.IsVisible(), FALSE, FALSE);
    RecalcLayout();
}

void CMainFrame::OnUpdateViewPatientPanel(CCmdUI* pCmdUI)
{
    pCmdUI->SetCheck(m_wndLeftPanel.IsVisible());
}

void CMainFrame::OnFileOpenDicom()
{
    CFolderPickerDialog dlg(nullptr, OFN_FILEMUSTEXIST, this);
    if (dlg.DoModal() != IDOK)
        return;

    const CString path = dlg.GetPathName();

    CViewportContainer* pView = DYNAMIC_DOWNCAST(CViewportContainer, GetActiveView());
    if (pView == nullptr)
    {
        AfxMessageBox(_T("Viewport is not ready."), MB_ICONWARNING);
        return;
    }
    pView->SetViewListener(this);   // measurements now flow to the right panel

    std::vector<SeriesEntry> series;
    int selected = 0;
    DicomVolumeMeta meta;
    CString error;
    BeginWaitCursor();
    const bool ok = pView->OpenDirectory(path, series, selected, meta, error);
    EndWaitCursor();

    if (!ok)
    {
        AfxMessageBox(_T("Failed to load DICOM series:\n") + error, MB_ICONERROR);
        return;
    }

    m_wndLeftPanel.SetSeriesList(series, selected);   // click another to switch
    UpdatePatientPanel(meta);
}

void CMainFrame::UpdatePatientPanel(const DicomVolumeMeta& meta)
{
    m_wndLeftPanel.ClearPatientInfo();
    m_wndLeftPanel.SetPatientField(_T("Name"),      meta.patientName);
    m_wndLeftPanel.SetPatientField(_T("ID"),        meta.patientId);
    CString sexAge = meta.sex;
    if (!meta.age.IsEmpty())
    {
        if (!sexAge.IsEmpty()) sexAge += _T(" / ");
        sexAge += meta.age;
    }
    m_wndLeftPanel.SetPatientField(_T("Sex/Age"),   sexAge);
    m_wndLeftPanel.SetPatientField(_T("StudyDate"), meta.studyDate);
    m_wndLeftPanel.SetPatientField(_T("Modality"),  meta.modality);
    m_wndLeftPanel.SetPatientField(_T("Device"),    meta.device);

    CString wlww;
    wlww.Format(_T("WL:%d WW:%d"), static_cast<int>(meta.windowLevel),
                static_cast<int>(meta.windowWidth));
    const int idx = m_wndStatusBar.CommandToIndex(ID_INDICATOR_WLWW);
    if (idx >= 0)
        m_wndStatusBar.SetPaneText(idx, wlww);
}

LRESULT CMainFrame::OnSeriesSelected(WPARAM wParam, LPARAM /*lParam*/)
{
    CViewportContainer* pView = DYNAMIC_DOWNCAST(CViewportContainer, GetActiveView());
    if (pView == nullptr)
        return 0;

    DicomVolumeMeta meta;
    CString error;
    BeginWaitCursor();
    const bool ok = pView->LoadSeriesIndex(static_cast<int>(wParam), meta, error);
    EndWaitCursor();

    if (ok)
        UpdatePatientPanel(meta);
    else
        AfxMessageBox(_T("Failed to load series:\n") + error, MB_ICONERROR);
    return 0;
}
