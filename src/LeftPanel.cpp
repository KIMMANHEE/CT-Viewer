#include "pch.h"
#include "LeftPanel.h"
#include "Resource.h"
#include "Theme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

IMPLEMENT_DYNAMIC(CLeftPanel, CDockablePane)

BEGIN_MESSAGE_MAP(CLeftPanel, CDockablePane)
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_NOTIFY(NM_CLICK, IDC_SERIES_LIST, &CLeftPanel::OnSeriesClick)
END_MESSAGE_MAP()

int CLeftPanel::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDockablePane::OnCreate(lpCreateStruct) == -1)
        return -1;

    const DWORD listStyle = WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL |
                            LVS_SHOWSELALWAYS | WS_BORDER;

    if (!m_patientInfo.Create(listStyle, CRect(0, 0, 0, 0), this, IDC_PATIENT_INFO_LIST) ||
        !m_seriesList.Create(listStyle, CRect(0, 0, 0, 0), this, IDC_SERIES_LIST))
    {
        return -1;
    }

    m_patientInfo.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_patientInfo.InsertColumn(0, _T("Field"), LVCFMT_LEFT, 90);
    m_patientInfo.InsertColumn(1, _T("Value"), LVCFMT_LEFT, 150);

    m_seriesList.SetExtendedStyle(LVS_EX_FULLROWSELECT);
    m_seriesList.InsertColumn(0, _T("Series"), LVCFMT_LEFT, 240);

    // Dark tone to match the mockup panels.
    m_patientInfo.SetBkColor(theme::kBgPanel);
    m_patientInfo.SetTextBkColor(theme::kBgPanel);
    m_patientInfo.SetTextColor(theme::kText);
    m_seriesList.SetBkColor(theme::kBgPanel);
    m_seriesList.SetTextBkColor(theme::kBgPanel);
    m_seriesList.SetTextColor(theme::kText);

    SeedPlaceholders();
    LayoutChildren();
    return 0;
}

void CLeftPanel::OnSize(UINT nType, int cx, int cy)
{
    CDockablePane::OnSize(nType, cx, cy);
    LayoutChildren();
}

void CLeftPanel::LayoutChildren()
{
    if (!::IsWindow(m_patientInfo.GetSafeHwnd()) || !::IsWindow(m_seriesList.GetSafeHwnd()))
        return;

    CRect rc;
    GetClientRect(rc);

    const int gap = 4;
    const int topH = rc.Height() / 3;   // patient info gets top third
    m_patientInfo.SetWindowPos(nullptr, rc.left, rc.top, rc.Width(), topH,
                               SWP_NOZORDER | SWP_NOACTIVATE);
    m_seriesList.SetWindowPos(nullptr, rc.left, rc.top + topH + gap,
                              rc.Width(), rc.Height() - topH - gap,
                              SWP_NOZORDER | SWP_NOACTIVATE);
}

void CLeftPanel::SeedPlaceholders()
{
    // Placeholder rows (replaced by real tags in M1).
    LPCTSTR fields[][2] = {
        { _T("Name"),     _T("—") },
        { _T("ID"),       _T("—") },
        { _T("Sex/Age"),  _T("—") },
        { _T("StudyDate"),_T("—") },
        { _T("Modality"), _T("—") },
        { _T("Device"),   _T("—") },
    };
    for (auto& f : fields)
    {
        int row = m_patientInfo.InsertItem(m_patientInfo.GetItemCount(), f[0]);
        m_patientInfo.SetItemText(row, 1, f[1]);
    }
    m_seriesList.InsertItem(0, _T("(no series loaded)"));
}

void CLeftPanel::SetPatientField(const CString& key, const CString& value)
{
    // Update existing field if present, else append.
    LVFINDINFO fi{};
    fi.flags = LVFI_STRING;
    fi.psz = key;
    int row = m_patientInfo.FindItem(&fi);
    if (row < 0)
        row = m_patientInfo.InsertItem(m_patientInfo.GetItemCount(), key);
    m_patientInfo.SetItemText(row, 1, value);
}

void CLeftPanel::ClearPatientInfo()
{
    // Only the patient fields — the series list is owned by SetSeriesList and
    // must not be wiped when the patient panel is refreshed.
    m_patientInfo.DeleteAllItems();
}

void CLeftPanel::SetSeriesSummary(const CString& text)
{
    m_seriesList.DeleteAllItems();
    m_seriesList.InsertItem(0, text);
}

void CLeftPanel::SetSeriesList(const std::vector<SeriesEntry>& series, int selected)
{
    m_seriesList.DeleteAllItems();
    for (size_t i = 0; i < series.size(); ++i)
    {
        const SeriesEntry& e = series[i];
        CString desc = e.description.IsEmpty() ? _T("(series)") : e.description;
        if (!e.modality.IsEmpty())
            desc = e.modality + _T(" ") + desc;

        CString label;
        label.Format(_T("%s  %dx%d  %d imgs"), desc.GetString(), e.cols, e.rows, e.imageCount);
        m_seriesList.InsertItem(static_cast<int>(i), label);
    }
    if (selected >= 0 && selected < static_cast<int>(series.size()))
    {
        m_seriesList.SetItemState(selected, LVIS_SELECTED | LVIS_FOCUSED,
                                  LVIS_SELECTED | LVIS_FOCUSED);
        m_seriesList.EnsureVisible(selected, FALSE);
    }
}

void CLeftPanel::OnSeriesClick(NMHDR* pNMHDR, LRESULT* pResult)
{
    const NMITEMACTIVATE* nm = reinterpret_cast<NMITEMACTIVATE*>(pNMHDR);
    if (nm->iItem >= 0)
    {
        if (CFrameWnd* frame = GetParentFrame())
            frame->PostMessage(WM_APP_SERIES_SELECTED, static_cast<WPARAM>(nm->iItem), 0);
    }
    *pResult = 0;
}
