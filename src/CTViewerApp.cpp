#include "pch.h"
#include "CTViewerApp.h"
#include "CTViewerDoc.h"
#include "MainFrame.h"
#include "ViewportContainer.h"
#include "Resource.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// ---------------------------------------------------------------------------
// About dialog
// ---------------------------------------------------------------------------
class CAboutDlg : public CDialogEx
{
public:
    CAboutDlg() : CDialogEx(IDD_ABOUTBOX) {}
    enum { IDD = IDD_ABOUTBOX };
protected:
    void DoDataExchange(CDataExchange* pDX) override { CDialogEx::DoDataExchange(pDX); }
    DECLARE_MESSAGE_MAP()
};

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()

// ---------------------------------------------------------------------------
// CCTViewerApp
// ---------------------------------------------------------------------------
BEGIN_MESSAGE_MAP(CCTViewerApp, CWinAppEx)
    ON_COMMAND(ID_APP_ABOUT, &CCTViewerApp::OnAppAbout)
    ON_COMMAND(ID_FILE_OPEN_DICOM, &CCTViewerApp::OnFileOpenDicom)
END_MESSAGE_MAP()

CCTViewerApp theApp;

CCTViewerApp::CCTViewerApp() noexcept
{
    SetAppID(_T("CTDicomViewer.App.1"));
}

BOOL CCTViewerApp::InitInstance()
{
    INITCOMMONCONTROLSEX InitCtrls;
    InitCtrls.dwSize = sizeof(InitCtrls);
    InitCtrls.dwICC = ICC_WIN95_CLASSES;
    InitCommonControlsEx(&InitCtrls);

    CWinAppEx::InitInstance();

    SetRegistryKey(_T("CT DICOM Viewer"));

    InitContextMenuManager();
    InitKeyboardManager();
    InitTooltipManager();

    CMFCToolTipInfo ttParams;
    ttParams.m_bVislManagerTheme = TRUE;
    GetTooltipManager()->SetTooltipParams(
        AFX_TOOLTIP_TYPE_ALL, RUNTIME_CLASS(CMFCToolTipCtrl), &ttParams);

    // Single-document template: MFC owns view sizing relative to the docked
    // panel, so the 2x2 viewport always fills the remaining client area.
    // The document is intentionally empty — this is a pure viewer.
    CSingleDocTemplate* pDocTemplate = new CSingleDocTemplate(
        IDR_MAINFRAME,
        RUNTIME_CLASS(CCTViewerDoc),
        RUNTIME_CLASS(CMainFrame),
        RUNTIME_CLASS(CViewportContainer));
    if (!pDocTemplate)
        return FALSE;
    AddDocTemplate(pDocTemplate);

    // Parse command line but do NOT auto-open a file; start with an empty viewer.
    CCommandLineInfo cmdInfo;
    cmdInfo.m_nShellCommand = CCommandLineInfo::FileNew;
    ParseCommandLine(cmdInfo);

    if (!ProcessShellCommand(cmdInfo))
        return FALSE;

    m_pMainWnd->ShowWindow(SW_SHOWMAXIMIZED);
    m_pMainWnd->UpdateWindow();
    return TRUE;
}

int CCTViewerApp::ExitInstance()
{
    return CWinAppEx::ExitInstance();
}

void CCTViewerApp::OnAppAbout()
{
    CAboutDlg aboutDlg;
    aboutDlg.DoModal();
}

void CCTViewerApp::OnFileOpenDicom()
{
    // M1 will wire the DICOM series loader here. For M0 we only prove the
    // command routes; pick a directory so the flow is exercisable.
    CFolderPickerDialog dlg(nullptr, OFN_FILEMUSTEXIST, m_pMainWnd);
    if (dlg.DoModal() == IDOK)
    {
        CString path = dlg.GetPathName();
        AfxMessageBox(_T("Selected DICOM directory (loader lands in M1):\n") + path,
                      MB_ICONINFORMATION);
    }
}
