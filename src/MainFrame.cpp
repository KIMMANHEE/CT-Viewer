#include "pch.h"
#include "MainFrame.h"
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

    return 0;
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
