#include "pch.h"
#include "MeasurePanel.h"
#include "Theme.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

IMPLEMENT_DYNAMIC(CMeasurePanel, CDockablePane)

BEGIN_MESSAGE_MAP(CMeasurePanel, CDockablePane)
    ON_WM_CREATE()
    ON_WM_SIZE()
END_MESSAGE_MAP()

int CMeasurePanel::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDockablePane::OnCreate(lpCreateStruct) == -1)
        return -1;

    const DWORD style = WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL |
                        LVS_SHOWSELALWAYS | WS_BORDER;
    if (!m_list.Create(style, CRect(0, 0, 0, 0), this, 1))
        return -1;

    m_list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_list.InsertColumn(0, _T("#"),     LVCFMT_LEFT, 32);
    m_list.InsertColumn(1, _T("Type"),  LVCFMT_LEFT, 70);
    m_list.InsertColumn(2, _T("View"),  LVCFMT_LEFT, 110);
    m_list.InsertColumn(3, _T("Value"), LVCFMT_RIGHT, 90);

    m_list.SetBkColor(theme::kBgPanel);
    m_list.SetTextBkColor(theme::kBgPanel);
    m_list.SetTextColor(theme::kText);
    return 0;
}

void CMeasurePanel::OnSize(UINT nType, int cx, int cy)
{
    CDockablePane::OnSize(nType, cx, cy);
    if (::IsWindow(m_list.GetSafeHwnd()))
        m_list.SetWindowPos(nullptr, 0, 0, cx, cy, SWP_NOZORDER | SWP_NOACTIVATE);
}

void CMeasurePanel::AddMeasurement(const MeasurementInfo& m)
{
    if (!::IsWindow(m_list.GetSafeHwnd()))
        return;

    const int row = m_list.GetItemCount();

    CString idx;
    idx.Format(_T("%d"), row + 1);
    m_list.InsertItem(row, idx);

    m_list.SetItemText(row, 1, m.kind == 0 ? _T("Length") : _T("HU"));
    m_list.SetItemText(row, 2, m.viewName);

    CString value;
    if (m.kind == 0)
        value.Format(_T("%.1f mm"), m.value);
    else
        value.Format(_T("%.0f HU"), m.value);
    m_list.SetItemText(row, 3, value);

    m_list.EnsureVisible(row, FALSE);
}

void CMeasurePanel::Clear()
{
    if (::IsWindow(m_list.GetSafeHwnd()))
        m_list.DeleteAllItems();
}
