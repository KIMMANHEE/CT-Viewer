#include "pch.h"
#include "ViewportContainer.h"
#include "Resource.h"
#include "Theme.h"

// Windows macro / C++ reconciliation before the VTK headers pulled in below.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#include "DicomSeriesLoader.h"
#include "ViewEvents.h"
#include <vtkImageData.h>
#include <vtkSmartPointer.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

IMPLEMENT_DYNCREATE(CViewportContainer, CView)

BEGIN_MESSAGE_MAP(CViewportContainer, CView)
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_WM_ERASEBKGND()
    ON_COMMAND(ID_VIEW_LAYOUT_3, &CViewportContainer::OnViewLayout3)
    ON_COMMAND(ID_VIEW_LAYOUT_4, &CViewportContainer::OnViewLayout4)
    ON_UPDATE_COMMAND_UI(ID_VIEW_LAYOUT_3, &CViewportContainer::OnUpdateViewLayout3)
    ON_UPDATE_COMMAND_UI(ID_VIEW_LAYOUT_4, &CViewportContainer::OnUpdateViewLayout4)
    ON_COMMAND(ID_MEASURE_LENGTH, &CViewportContainer::OnMeasureLength)
    ON_COMMAND(ID_MEASURE_HU, &CViewportContainer::OnMeasureHu)
    ON_UPDATE_COMMAND_UI(ID_MEASURE_HU, &CViewportContainer::OnUpdateMeasureHu)
    ON_COMMAND(ID_MEASURE_CLEAR, &CViewportContainer::OnMeasureClear)
    ON_COMMAND(ID_VIEW_CROSSHAIR, &CViewportContainer::OnViewCrosshair)
    ON_UPDATE_COMMAND_UI(ID_VIEW_CROSSHAIR, &CViewportContainer::OnUpdateViewCrosshair)
END_MESSAGE_MAP()

namespace {
    constexpr UINT kChildIdBase = 1100;
    constexpr int  kGap = 3;   // dark gutter between viewports
}

CViewportContainer::CViewportContainer() noexcept = default;

void CViewportContainer::OnDraw(CDC* /*pDC*/)
{
    // Nothing to draw here — each child CVtkRenderView renders itself.
}

bool CViewportContainer::ShowVolumeFromFiles(const std::vector<CString>& files,
                                             DicomVolumeMeta& meta, CString& error)
{
    vtkSmartPointer<vtkImageData> volume = DicomSeriesLoader::LoadSeries(files, meta, error);
    if (volume == nullptr)
        return false;

    // 0=Axial, 1=Sagittal, 2=Coronal share the one volume as 2D planes.
    for (int i = 0; i < 3; ++i)
        m_views[i].ShowVolume(volume, meta.windowLevel, meta.windowWidth);
    // 3=3D volume rendering of the same volume.
    m_views[3].ShowVolumeRendering(volume);

    LayoutViews();
    return true;
}

bool CViewportContainer::OpenDirectory(const CString& directory,
                                       std::vector<SeriesEntry>& seriesOut,
                                       int& selectedIndex, DicomVolumeMeta& meta, CString& error)
{
    DicomSeriesLoader::ScanDirectory(directory, m_seriesList);
    if (m_seriesList.empty())
    {
        error = _T("No readable DICOM series found in the selected directory.");
        return false;
    }

    // Default to the largest series (most images).
    size_t best = 0;
    for (size_t i = 1; i < m_seriesList.size(); ++i)
        if (m_seriesList[i].imageCount > m_seriesList[best].imageCount) best = i;

    selectedIndex = static_cast<int>(best);
    seriesOut = m_seriesList;
    return ShowVolumeFromFiles(m_seriesList[best].files, meta, error);
}

bool CViewportContainer::LoadSeriesIndex(int index, DicomVolumeMeta& meta, CString& error)
{
    if (index < 0 || index >= static_cast<int>(m_seriesList.size()))
    {
        error = _T("Invalid series index.");
        return false;
    }
    return ShowVolumeFromFiles(m_seriesList[index].files, meta, error);
}

void CViewportContainer::SetViewListener(IViewListener* listener)
{
    m_listener = listener;
    for (auto& view : m_views)
        view.SetListener(listener);
}

int CViewportContainer::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CView::OnCreate(lpCreateStruct) == -1)
        return -1;

    const CVtkRenderView::ViewKind kinds[4] = {
        CVtkRenderView::ViewKind::Axial,
        CVtkRenderView::ViewKind::Sagittal,
        CVtkRenderView::ViewKind::Coronal,
        CVtkRenderView::ViewKind::Volume3D,
    };
    for (int i = 0; i < 4; ++i)
    {
        if (!m_views[i].CreateEmbedded(this, kinds[i], kChildIdBase + i))
        {
            TRACE1("Failed to create VTK viewport %d\n", i);
            return -1;
        }
        m_views[i].SetCrosshairSink(this);
    }
    return 0;
}

void CViewportContainer::LayoutViews()
{
    if (!::IsWindow(m_views[0].GetSafeHwnd()))
        return;

    CRect rc;
    GetClientRect(rc);

    const int cellW = (rc.Width()  - kGap) / 2;
    const int cellH = (rc.Height() - kGap) / 2;
    const int rightX = rc.left + cellW + kGap;
    const int botY   = rc.top  + cellH + kGap;

    // 0=Axial TL, 1=Sagittal TR, 2=Coronal BL, 3=3D BR
    const CRect cells[4] = {
        CRect(rc.left, rc.top, rc.left + cellW, rc.top + cellH),
        CRect(rightX,  rc.top, rightX + cellW, rc.top + cellH),
        CRect(rc.left, botY,   rc.left + cellW, botY + cellH),
        CRect(rightX,  botY,   rightX + cellW, botY + cellH),
    };

    for (int i = 0; i < 4; ++i)
    {
        const bool visible = (i < 3) || (m_layout == 4);
        m_views[i].ShowWindow(visible ? SW_SHOW : SW_HIDE);
        if (visible)
        {
            m_views[i].MoveWindow(cells[i], TRUE);
            m_views[i].RenderNow();
        }
    }
}

void CViewportContainer::OnSize(UINT nType, int cx, int cy)
{
    CView::OnSize(nType, cx, cy);
    LayoutViews();
}

BOOL CViewportContainer::OnEraseBkgnd(CDC* pDC)
{
    // Fill the gutters/blank cell with the dark app background.
    CRect rc;
    GetClientRect(rc);
    CBrush brush(theme::kBgWindow);
    pDC->FillRect(rc, &brush);
    return TRUE;
}

void CViewportContainer::OnViewLayout3()
{
    m_layout = 3;
    LayoutViews();
}

void CViewportContainer::OnViewLayout4()
{
    m_layout = 4;
    LayoutViews();
}

void CViewportContainer::OnUpdateViewLayout3(CCmdUI* pCmdUI)
{
    pCmdUI->SetRadio(m_layout == 3);
}

void CViewportContainer::OnUpdateViewLayout4(CCmdUI* pCmdUI)
{
    pCmdUI->SetRadio(m_layout == 4);
}

void CViewportContainer::OnMeasureLength()
{
    // Length, HU probe and crosshair all use the left button — only one at a time.
    m_huMode = false;
    m_crosshairMode = false;
    for (int i = 0; i < 3; ++i)
    {
        m_views[i].SetHuProbeMode(false);
        m_views[i].SetCrosshairMode(false);
        m_views[i].AddDistanceMeasurement();   // arm a new line in each planar view
    }
}

void CViewportContainer::OnMeasureHu()
{
    m_huMode = !m_huMode;
    if (m_huMode && m_crosshairMode)   // exclusive with crosshair
    {
        m_crosshairMode = false;
        for (int i = 0; i < 3; ++i)
            m_views[i].SetCrosshairMode(false);
    }
    for (int i = 0; i < 3; ++i)   // planar views only
        m_views[i].SetHuProbeMode(m_huMode);
}

void CViewportContainer::OnUpdateMeasureHu(CCmdUI* pCmdUI)
{
    pCmdUI->SetCheck(m_huMode);
}

void CViewportContainer::OnMeasureClear()
{
    m_huMode = false;
    for (int i = 0; i < 3; ++i)
    {
        m_views[i].SetHuProbeMode(false);
        m_views[i].ClearMeasurements();
    }
    if (m_listener)
        m_listener->OnMeasurementsCleared();
}

void CViewportContainer::OnViewCrosshair()
{
    m_crosshairMode = !m_crosshairMode;
    if (m_crosshairMode && m_huMode)   // crosshair and HU probe are exclusive
    {
        m_huMode = false;
        for (int i = 0; i < 3; ++i)
            m_views[i].SetHuProbeMode(false);
    }
    for (int i = 0; i < 3; ++i)
        m_views[i].SetCrosshairMode(m_crosshairMode);
}

void CViewportContainer::OnUpdateViewCrosshair(CCmdUI* pCmdUI)
{
    pCmdUI->SetCheck(m_crosshairMode);
}

void CViewportContainer::OnCrosshairPicked(double x, double y, double z)
{
    for (int i = 0; i < 3; ++i)   // sync all planar views to the picked point
        m_views[i].SetCrosshairWorld(x, y, z);
}
