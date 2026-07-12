#include "pch.h"
#include "VtkRenderView.h"
#include "Theme.h"

// Reconcile Windows macros with VTK's C++ API before pulling in VTK headers.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <algorithm>
#include <cmath>

#include <vtkSmartPointer.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkImageViewer2.h>
#include <vtkImageData.h>
#include <vtkCornerAnnotation.h>
#include <vtkTextProperty.h>
#include <vtkInteractorStyleImage.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// ---------------------------------------------------------------------------
// pImpl: all VTK objects live here, out of the header.
// ---------------------------------------------------------------------------
struct CVtkRenderView::Impl
{
    vtkSmartPointer<vtkRenderWindow>            renderWindow;
    vtkSmartPointer<vtkRenderWindowInteractor>  interactor;
    vtkSmartPointer<vtkImageViewer2>            viewer;
    vtkSmartPointer<vtkCornerAnnotation>        annotation;
    vtkSmartPointer<vtkImageData>               image;
};

// Build a synthetic 256x256 grayscale slice so M0 proves the image pipeline
// (vtkImageData -> vtkImageViewer2) without needing the DCMTK loader (that
// arrives in M1). A soft radial gradient reads like a placeholder CT slice.
static vtkSmartPointer<vtkImageData> MakePlaceholderSlice()
{
    const int N = 256;
    auto img = vtkSmartPointer<vtkImageData>::New();
    img->SetDimensions(N, N, 1);
    img->SetSpacing(1.0, 1.0, 1.0);
    img->AllocateScalars(VTK_UNSIGNED_SHORT, 1);

    auto* ptr = static_cast<unsigned short*>(img->GetScalarPointer());
    const double cx = N / 2.0, cy = N / 2.0, rmax = N / 2.0;
    for (int y = 0; y < N; ++y)
    {
        for (int x = 0; x < N; ++x)
        {
            const double dx = x - cx, dy = y - cy;
            const double r = std::sqrt(dx * dx + dy * dy) / rmax;   // 0..~1
            double v = 1.0 - (r > 1.0 ? 1.0 : r);
            ptr[y * N + x] = static_cast<unsigned short>(v * 4095.0); // 12-bit-ish
        }
    }
    img->Modified();
    return img;
}

// ---------------------------------------------------------------------------
BEGIN_MESSAGE_MAP(CVtkRenderView, CWnd)
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

CVtkRenderView::CVtkRenderView() noexcept : m_impl(std::make_unique<Impl>()) {}
CVtkRenderView::~CVtkRenderView() = default;

const char* CVtkRenderView::KindLabel(ViewKind kind)
{
    switch (kind)
    {
    case ViewKind::Axial:    return "Axial (Top)";
    case ViewKind::Sagittal: return "Sagittal (Side)";
    case ViewKind::Coronal:  return "Coronal (Front)";
    case ViewKind::Volume3D: return "3D (Volume)";
    }
    return "";
}

BOOL CVtkRenderView::CreateEmbedded(CWnd* pParent, ViewKind kind, UINT nID)
{
    m_kind = kind;

    // CS_OWNDC is required for a stable OpenGL context; no background brush so
    // VTK owns all painting (avoids flicker).
    LPCTSTR cls = AfxRegisterWndClass(
        CS_OWNDC | CS_DBLCLKS,
        ::LoadCursor(nullptr, IDC_ARROW),
        nullptr, nullptr);

    return CreateEx(0, cls, _T(""),
                    WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                    CRect(0, 0, 10, 10), pParent, nID);
}

int CVtkRenderView::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CWnd::OnCreate(lpCreateStruct) == -1)
        return -1;
    InitVtk();
    return 0;
}

void CVtkRenderView::InitVtk()
{
    // Factory produces the Win32 implementations on Windows.
    m_impl->renderWindow = vtkSmartPointer<vtkRenderWindow>::New();
    m_impl->interactor   = vtkSmartPointer<vtkRenderWindowInteractor>::New();
    m_impl->viewer       = vtkSmartPointer<vtkImageViewer2>::New();
    m_impl->annotation   = vtkSmartPointer<vtkCornerAnnotation>::New();
    m_impl->image        = MakePlaceholderSlice();

    // Parent the VTK render window inside this CWnd.
    m_impl->renderWindow->SetParentId(GetSafeHwnd());

    CRect rc;
    GetClientRect(rc);
    m_impl->renderWindow->SetSize(std::max<int>(rc.Width(), 1),
                                  std::max<int>(rc.Height(), 1));

    // vtkImageViewer2 gives us scroll + WL/WW interaction out of the box (M2).
    m_impl->viewer->SetRenderWindow(m_impl->renderWindow);
    m_impl->viewer->SetupInteractor(m_impl->interactor);
    m_impl->viewer->SetInputData(m_impl->image);

    // Dark viewport background to match the mockup tone.
    m_impl->viewer->GetRenderer()->SetBackground(
        theme::kViewportBgR, theme::kViewportBgG, theme::kViewportBgB);

    // Corner annotation names the view (top-left corner).
    m_impl->annotation->SetText(2 /* upper-left */, KindLabel(m_kind));
    m_impl->annotation->GetTextProperty()->SetColor(0.29, 0.74, 0.97); // cyan
    m_impl->annotation->GetTextProperty()->SetFontSize(14);
    m_impl->viewer->GetRenderer()->AddViewProp(m_impl->annotation);

    m_impl->interactor->Initialize();
    m_impl->viewer->Render();
}

void CVtkRenderView::ShutdownVtk()
{
    if (m_impl && m_impl->interactor)
        m_impl->interactor->TerminateApp();
    if (m_impl)
    {
        m_impl->annotation = nullptr;
        m_impl->viewer = nullptr;
        m_impl->interactor = nullptr;
        m_impl->renderWindow = nullptr;
        m_impl->image = nullptr;
    }
}

void CVtkRenderView::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    if (m_impl && m_impl->renderWindow && cx > 0 && cy > 0)
    {
        m_impl->renderWindow->SetSize(cx, cy);
        // Keep the VTK child window aligned to our client area.
        if (HWND hVtk = static_cast<HWND>(m_impl->renderWindow->GetGenericWindowId()))
            ::MoveWindow(hVtk, 0, 0, cx, cy, TRUE);
        m_impl->viewer->Render();
    }
}

BOOL CVtkRenderView::OnEraseBkgnd(CDC* /*pDC*/)
{
    // VTK paints the whole area; suppress MFC background erase to avoid flicker.
    return TRUE;
}

void CVtkRenderView::ShowVolume(vtkImageData* volume, double windowLevel, double windowWidth)
{
    if (!m_impl || !m_impl->viewer || volume == nullptr)
        return;
    if (m_kind == ViewKind::Volume3D)
        return;   // 3D volume rendering is a later milestone

    m_impl->image = volume;                 // retain a reference
    m_impl->viewer->SetInputData(volume);

    switch (m_kind)
    {
    case ViewKind::Axial:    m_impl->viewer->SetSliceOrientationToXY(); break; // Z stacks
    case ViewKind::Coronal:  m_impl->viewer->SetSliceOrientationToXZ(); break;
    case ViewKind::Sagittal: m_impl->viewer->SetSliceOrientationToYZ(); break;
    default: break;
    }

    const int mid = (m_impl->viewer->GetSliceMin() + m_impl->viewer->GetSliceMax()) / 2;
    m_impl->viewer->SetSlice(mid);
    m_impl->viewer->SetColorLevel(windowLevel);
    m_impl->viewer->SetColorWindow(windowWidth);

    m_impl->annotation->SetText(2 /* upper-left */, KindLabel(m_kind));
    m_impl->viewer->GetRenderer()->ResetCamera();
    m_impl->viewer->Render();
}

void CVtkRenderView::RenderNow()
{
    if (m_impl && m_impl->viewer)
        m_impl->viewer->Render();
}

void CVtkRenderView::PostNcDestroy()
{
    ShutdownVtk();
    // This window is a stack/aggregate member of the container; do not delete this.
}
