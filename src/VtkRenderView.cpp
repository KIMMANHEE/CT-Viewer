#include "pch.h"
#include "VtkRenderView.h"
#include "Theme.h"
#include "ViewEvents.h"

// Reconcile Windows macros with VTK's C++ API before pulling in VTK headers.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include <vtkSmartPointer.h>
#include <vtkNew.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkImageViewer2.h>
#include <vtkImageData.h>
#include <vtkCornerAnnotation.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkCoordinate.h>
#include <vtkInteractorStyleImage.h>
#include <vtkCallbackCommand.h>
#include <vtkCommand.h>
#include <vtkCellPicker.h>
#include <vtkWorldPointPicker.h>
#include <vtkDistanceWidget.h>
#include <vtkDistanceRepresentation2D.h>
#include <vtkAxisActor2D.h>
#include <vtkProperty2D.h>
#include <vtkLineSource.h>
#include <vtkPolyDataMapper.h>
#include <vtkActor.h>
#include <vtkProperty.h>
#include <vtkCamera.h>
#include <vtkSmartVolumeMapper.h>
#include <vtkVolume.h>
#include <vtkVolumeProperty.h>
#include <vtkColorTransferFunction.h>
#include <vtkPiecewiseFunction.h>
#include <vtkInteractorStyleTrackballCamera.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// ---------------------------------------------------------------------------
// pImpl: all VTK objects live here, out of the header.
// ---------------------------------------------------------------------------
// One placed distance widget plus the bookkeeping to report it exactly once.
struct DistanceEntry
{
    vtkSmartPointer<vtkDistanceWidget>  widget;
    vtkSmartPointer<vtkCallbackCommand> endCmd;
    CVtkRenderView* owner = nullptr;
    bool reported = false;
};

struct CVtkRenderView::Impl
{
    vtkSmartPointer<vtkRenderWindow>            renderWindow;
    vtkSmartPointer<vtkRenderWindowInteractor>  interactor;
    vtkSmartPointer<vtkImageViewer2>            viewer;
    vtkSmartPointer<vtkCornerAnnotation>        annotation;
    vtkSmartPointer<vtkTextActor>               hud;          // centered WL/WW popup
    vtkSmartPointer<vtkCallbackCommand>         hudCmd;
    vtkSmartPointer<vtkImageData>               image;
    vtkSmartPointer<vtkCallbackCommand>         wheelCmd;     // wheel -> slice scroll
    vtkSmartPointer<vtkCallbackCommand>         interactCmd;  // WL/WW, zoom -> overlay
    vtkSmartPointer<vtkCallbackCommand>         moveCmd;      // mouse move -> status readout
    vtkSmartPointer<vtkCallbackCommand>         clickCmd;     // left-click -> HU probe
    double refParallelScale = 0.0;                            // 100% zoom reference
    vtkSmartPointer<vtkCellPicker>              picker;       // HU probe (needs a voxel)
    vtkSmartPointer<vtkWorldPointPicker>        worldPicker;  // crosshair (any point)
    std::vector<std::unique_ptr<DistanceEntry>> distances;

    // Crosshair (2b): two in-plane lines + a left-click observer.
    vtkSmartPointer<vtkCallbackCommand>         crosshairCmd;
    vtkSmartPointer<vtkLineSource>              chSrcH, chSrcV;
    vtkSmartPointer<vtkActor>                   chActH, chActV;

    // 3D view (Volume3D only): GPU/CPU volume ray casting.
    vtkSmartPointer<vtkRenderer>                volRenderer;
    vtkSmartPointer<vtkSmartVolumeMapper>       volMapper;
    vtkSmartPointer<vtkVolume>                  volume3d;
    vtkSmartPointer<vtkColorTransferFunction>   volColor;
    vtkSmartPointer<vtkPiecewiseFunction>       volOpacity;
    vtkSmartPointer<vtkCallbackCommand>         keyCmd;
    double densityCenter = 200.0;   // HU center of the opacity ramp (+/- shifts it)
    unsigned long huObserverTag = 0;
    unsigned long crosshairTag = 0;
    bool hasVolume = false;
    bool huMode = false;
    bool crosshairMode = false;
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

    // Interaction observers (M2) — only for the 2D planar views. The 3D view
    // uses a trackball camera (see ShowVolumeRendering) and none of these apply.
    if (m_kind != ViewKind::Volume3D)
    {
        // vtkInteractorStyleImage already gives left-drag WL/WW, right-drag
        // zoom, middle-drag pan; we add wheel->slice scroll and refresh the
        // corner overlay on any interaction.
        m_impl->wheelCmd = vtkSmartPointer<vtkCallbackCommand>::New();
        m_impl->wheelCmd->SetCallback(&CVtkRenderView::OnVtkEvent);
        m_impl->wheelCmd->SetClientData(this);
        m_impl->wheelCmd->SetAbortFlagOnExecute(1);   // suppress the default wheel zoom
        m_impl->interactor->AddObserver(vtkCommand::MouseWheelForwardEvent,  m_impl->wheelCmd, 1.0);
        m_impl->interactor->AddObserver(vtkCommand::MouseWheelBackwardEvent, m_impl->wheelCmd, 1.0);

        m_impl->interactCmd = vtkSmartPointer<vtkCallbackCommand>::New();
        m_impl->interactCmd->SetCallback(&CVtkRenderView::OnVtkEvent);
        m_impl->interactCmd->SetClientData(this);
        m_impl->interactor->AddObserver(vtkCommand::InteractionEvent, m_impl->interactCmd);

        // Mouse move -> live status-bar readout (position / HU / zoom / WL·WW).
        m_impl->moveCmd = vtkSmartPointer<vtkCallbackCommand>::New();
        m_impl->moveCmd->SetCallback(&CVtkRenderView::OnVtkEvent);
        m_impl->moveCmd->SetClientData(this);
        m_impl->interactor->AddObserver(vtkCommand::MouseMoveEvent, m_impl->moveCmd);
    }

    // Centered WL/WW HUD popup, shown only while the user drags to window/level
    // (mockup state 2a).
    m_impl->hud = vtkSmartPointer<vtkTextActor>::New();
    m_impl->hud->GetTextProperty()->SetFontSize(22);
    m_impl->hud->GetTextProperty()->SetColor(0.29, 0.87, 0.50);
    m_impl->hud->GetTextProperty()->SetJustificationToCentered();
    m_impl->hud->GetTextProperty()->SetVerticalJustificationToCentered();
    m_impl->hud->GetPositionCoordinate()->SetCoordinateSystemToNormalizedViewport();
    m_impl->hud->GetPositionCoordinate()->SetValue(0.5, 0.5);
    m_impl->hud->SetVisibility(0);
    m_impl->viewer->GetRenderer()->AddViewProp(m_impl->hud);

    if (auto* style = m_impl->interactor->GetInteractorStyle())
    {
        m_impl->hudCmd = vtkSmartPointer<vtkCallbackCommand>::New();
        m_impl->hudCmd->SetCallback(&CVtkRenderView::OnVtkEvent);
        m_impl->hudCmd->SetClientData(this);
        style->AddObserver(vtkCommand::StartWindowLevelEvent, m_impl->hudCmd);
        style->AddObserver(vtkCommand::WindowLevelEvent,      m_impl->hudCmd);
        style->AddObserver(vtkCommand::EndWindowLevelEvent,   m_impl->hudCmd);
    }

    m_impl->picker = vtkSmartPointer<vtkCellPicker>::New();
    m_impl->worldPicker = vtkSmartPointer<vtkWorldPointPicker>::New();

    // Crosshair line actors (hidden until a point is picked).
    auto makeCrosshairLine = [this]() {
        auto src = vtkSmartPointer<vtkLineSource>::New();
        auto mapper = vtkSmartPointer<vtkPolyDataMapper>::New();
        mapper->SetInputConnection(src->GetOutputPort());
        auto actor = vtkSmartPointer<vtkActor>::New();
        actor->SetMapper(mapper);
        actor->GetProperty()->SetColor(0.95, 0.80, 0.25);  // amber
        actor->GetProperty()->SetLineWidth(1.0);
        actor->SetVisibility(0);
        m_impl->viewer->GetRenderer()->AddActor(actor);
        return std::make_pair(src, actor);
    };
    {
        auto h = makeCrosshairLine();
        m_impl->chSrcH = h.first;  m_impl->chActH = h.second;
        auto v2 = makeCrosshairLine();
        m_impl->chSrcV = v2.first;  m_impl->chActV = v2.second;
    }

    m_impl->interactor->Initialize();
    UpdateOverlay();
    m_impl->viewer->Render();
}

void CVtkRenderView::OnVtkEvent(vtkObject* /*caller*/, unsigned long eid,
                                void* clientData, void* /*callData*/)
{
    auto* self = static_cast<CVtkRenderView*>(clientData);
    if (self == nullptr || !self->m_impl || !self->m_impl->viewer)
        return;
    if (self->m_kind == ViewKind::Volume3D)
        return;   // the 3D view is driven by the trackball style, not these
    auto* v = self->m_impl->viewer.Get();

    if (eid == vtkCommand::MouseMoveEvent)
    {
        if (self->m_impl->hasVolume && self->m_listener)
        {
            CursorReadout r;
            r.wl = v->GetColorLevel();
            r.ww = v->GetColorWindow();
            if (auto* cam = v->GetRenderer()->GetActiveCamera())
            {
                const double ps = cam->GetParallelScale();
                r.zoomPercent = (self->m_impl->refParallelScale > 0.0 && ps > 0.0)
                    ? (self->m_impl->refParallelScale / ps * 100.0) : 100.0;
            }
            const int* ep = self->m_impl->interactor->GetEventPosition();
            if (self->m_impl->picker && self->m_impl->image)
            {
                self->m_impl->picker->Pick(ep[0], ep[1], 0, v->GetRenderer());
                if (self->m_impl->picker->GetCellId() >= 0)
                {
                    int ijk[3] = { 0, 0, 0 };
                    self->m_impl->picker->GetPointIJK(ijk);
                    r.ix = ijk[0]; r.iy = ijk[1]; r.iz = ijk[2];
                    r.hu = self->m_impl->image->GetScalarComponentAsDouble(ijk[0], ijk[1], ijk[2], 0);
                    r.valid = true;
                }
            }
            self->m_listener->OnCursorReadout(r);
        }
        return;
    }

    if (eid == vtkCommand::LeftButtonPressEvent)
    {
        // HU probe (F3-2): read the Hounsfield value at the clicked voxel.
        if (self->m_impl->huMode && self->m_impl->image && self->m_impl->picker)
        {
            const int* ep = self->m_impl->interactor->GetEventPosition();
            self->m_impl->picker->Pick(ep[0], ep[1], 0, v->GetRenderer());
            if (self->m_impl->picker->GetCellId() >= 0)
            {
                int ijk[3] = { 0, 0, 0 };
                self->m_impl->picker->GetPointIJK(ijk);
                const double hu =
                    self->m_impl->image->GetScalarComponentAsDouble(ijk[0], ijk[1], ijk[2], 0);
                char buf[64];
                std::snprintf(buf, sizeof(buf), "HU: %.0f", hu);
                self->m_impl->annotation->SetText(3, buf);   // upper-right
                v->Render();

                if (self->m_listener)
                {
                    MeasurementInfo mi;
                    mi.kind = 1;
                    mi.viewName = KindLabel(self->m_kind);
                    mi.value = hu;
                    self->m_listener->OnMeasurementAdded(mi);
                }
            }
        }
        else if (self->m_impl->crosshairMode && self->m_impl->image &&
                 self->m_impl->worldPicker && self->m_crosshairSink)
        {
            // Crosshair localize (2b): a world-point picker projects the click
            // onto the slice plane, so it works anywhere in the viewport (not
            // only on top of the image pixels).
            const int* ep = self->m_impl->interactor->GetEventPosition();
            self->m_impl->worldPicker->Pick(ep[0], ep[1], 0, v->GetRenderer());
            double wp[3] = { 0, 0, 0 };
            self->m_impl->worldPicker->GetPickPosition(wp);
            self->m_crosshairSink->OnCrosshairPicked(wp[0], wp[1], wp[2]);
        }
        return;
    }

    if (eid == vtkCommand::StartWindowLevelEvent || eid == vtkCommand::WindowLevelEvent)
    {
        if (self->m_impl->hud)
        {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "WW: %.0f\nWL: %.0f", v->GetColorWindow(), v->GetColorLevel());
            self->m_impl->hud->SetInput(buf);
            self->m_impl->hud->SetVisibility(1);
        }
        self->UpdateOverlay();
        v->Render();
        return;
    }
    if (eid == vtkCommand::EndWindowLevelEvent)
    {
        if (self->m_impl->hud)
            self->m_impl->hud->SetVisibility(0);
        self->UpdateOverlay();
        v->Render();
        return;
    }

    if (eid == vtkCommand::MouseWheelForwardEvent)
    {
        const int s = v->GetSlice();
        if (s < v->GetSliceMax()) v->SetSlice(s + 1);
    }
    else if (eid == vtkCommand::MouseWheelBackwardEvent)
    {
        const int s = v->GetSlice();
        if (s > v->GetSliceMin()) v->SetSlice(s - 1);
    }

    self->UpdateOverlay();
    v->Render();
}

void CVtkRenderView::UpdateOverlay()
{
    if (!m_impl || !m_impl->viewer || !m_impl->annotation)
        return;
    auto* v = m_impl->viewer.Get();

    // Upper-left: view name.
    m_impl->annotation->SetText(2, KindLabel(m_kind));

    if (!m_impl->hasVolume)
        return;   // placeholder: only the label is meaningful

    char buf[128];

    // Lower-left: window level / width.
    std::snprintf(buf, sizeof(buf), "WL: %.0f  WW: %.0f", v->GetColorLevel(), v->GetColorWindow());
    m_impl->annotation->SetText(0, buf);

    // Lower-right: slice number (1-based).
    const int smin = v->GetSliceMin(), smax = v->GetSliceMax();
    std::snprintf(buf, sizeof(buf), "Im %d/%d", v->GetSlice() - smin + 1, smax - smin + 1);
    m_impl->annotation->SetText(1, buf);
}

void CVtkRenderView::SetHuProbeMode(bool on)
{
    if (!m_impl || !m_impl->interactor)
        return;

    if (on && m_impl->huObserverTag == 0)
    {
        if (!m_impl->picker)
            m_impl->picker = vtkSmartPointer<vtkCellPicker>::New();
        if (!m_impl->clickCmd)
        {
            m_impl->clickCmd = vtkSmartPointer<vtkCallbackCommand>::New();
            m_impl->clickCmd->SetCallback(&CVtkRenderView::OnVtkEvent);
            m_impl->clickCmd->SetClientData(this);
            m_impl->clickCmd->SetAbortFlagOnExecute(1);   // suppress WL/WW while probing
        }
        m_impl->huObserverTag =
            m_impl->interactor->AddObserver(vtkCommand::LeftButtonPressEvent, m_impl->clickCmd, 1.0);
        m_impl->huMode = true;
    }
    else if (!on && m_impl->huObserverTag != 0)
    {
        m_impl->interactor->RemoveObserver(m_impl->huObserverTag);
        m_impl->huObserverTag = 0;
        m_impl->huMode = false;
    }
}

void CVtkRenderView::AddDistanceMeasurement()
{
    if (!m_impl || !m_impl->interactor || m_kind == ViewKind::Volume3D)
        return;

    auto entry = std::make_unique<DistanceEntry>();
    entry->owner = this;
    entry->widget = vtkSmartPointer<vtkDistanceWidget>::New();
    entry->widget->SetInteractor(m_impl->interactor);
    entry->widget->CreateDefaultRepresentation();

    if (auto* rep = vtkDistanceRepresentation2D::SafeDownCast(entry->widget->GetRepresentation()))
    {
        rep->SetLabelFormat("%.1f mm");                 // spacing is mm -> world distance is mm
        if (rep->GetAxis() && rep->GetAxis()->GetProperty())
            rep->GetAxis()->GetProperty()->SetColor(0.29, 0.87, 0.50); // green (기획서 §5)
    }

    // Report the distance to the UI once, when the second point completes it.
    entry->endCmd = vtkSmartPointer<vtkCallbackCommand>::New();
    entry->endCmd->SetCallback(&CVtkRenderView::OnDistanceEvent);
    entry->endCmd->SetClientData(entry.get());
    entry->widget->AddObserver(vtkCommand::EndInteractionEvent, entry->endCmd);

    entry->widget->On();   // now waiting for the user's two clicks
    m_impl->distances.push_back(std::move(entry));
}

void CVtkRenderView::OnDistanceEvent(vtkObject* /*caller*/, unsigned long /*eid*/,
                                     void* clientData, void* /*callData*/)
{
    auto* entry = static_cast<DistanceEntry*>(clientData);
    if (entry == nullptr || entry->reported || entry->owner == nullptr)
        return;

    auto* rep = vtkDistanceRepresentation2D::SafeDownCast(entry->widget->GetRepresentation());
    if (rep == nullptr)
        return;
    const double d = rep->GetDistance();
    if (d <= 0.0)
        return;   // only the first point placed so far

    entry->reported = true;
    if (entry->owner->m_listener)
    {
        MeasurementInfo mi;
        mi.kind = 0;
        mi.viewName = KindLabel(entry->owner->m_kind);
        mi.value = d;
        entry->owner->m_listener->OnMeasurementAdded(mi);
    }
}

void CVtkRenderView::ClearMeasurements()
{
    if (!m_impl)
        return;

    for (auto& e : m_impl->distances)
        if (e && e->widget) e->widget->Off();
    m_impl->distances.clear();

    if (m_impl->annotation)
        m_impl->annotation->SetText(3, "");   // clear the upper-right HU readout
    if (m_impl->viewer)
        m_impl->viewer->Render();
}

void CVtkRenderView::SetCrosshairMode(bool on)
{
    if (!m_impl || !m_impl->interactor)
        return;

    if (on && m_impl->crosshairTag == 0)
    {
        if (!m_impl->crosshairCmd)
        {
            m_impl->crosshairCmd = vtkSmartPointer<vtkCallbackCommand>::New();
            m_impl->crosshairCmd->SetCallback(&CVtkRenderView::OnVtkEvent);
            m_impl->crosshairCmd->SetClientData(this);
            m_impl->crosshairCmd->SetAbortFlagOnExecute(1);
        }
        m_impl->crosshairTag =
            m_impl->interactor->AddObserver(vtkCommand::LeftButtonPressEvent, m_impl->crosshairCmd, 1.0);
        m_impl->crosshairMode = true;
    }
    else if (!on && m_impl->crosshairTag != 0)
    {
        m_impl->interactor->RemoveObserver(m_impl->crosshairTag);
        m_impl->crosshairTag = 0;
        m_impl->crosshairMode = false;
        ClearCrosshair();
    }
}

void CVtkRenderView::SetCrosshairWorld(double x, double y, double z)
{
    if (!m_impl || !m_impl->image || !m_impl->viewer || m_kind == ViewKind::Volume3D)
        return;

    double b[6], o[3], s[3];
    m_impl->image->GetBounds(b);
    m_impl->image->GetOrigin(o);
    m_impl->image->GetSpacing(s);

    int slice = 0, ax = 2;   // ax = out-of-plane axis for this view
    switch (m_kind)
    {
    case ViewKind::Axial:    ax = 2; slice = static_cast<int>(std::lround((z - o[2]) / s[2])); break;
    case ViewKind::Coronal:  ax = 1; slice = static_cast<int>(std::lround((y - o[1]) / s[1])); break;
    case ViewKind::Sagittal: ax = 0; slice = static_cast<int>(std::lround((x - o[0]) / s[0])); break;
    default: break;
    }
    slice = std::max(m_impl->viewer->GetSliceMin(), std::min(slice, m_impl->viewer->GetSliceMax()));
    m_impl->viewer->SetSlice(slice);

    // Nudge the crosshair off the slice plane toward the camera so it is never
    // occluded by / z-fighting with the image. Parallel projection means this
    // does not change the on-screen position at all.
    double camPos[3] = { 0, 0, 0 };
    if (auto* cam = m_impl->viewer->GetRenderer()->GetActiveCamera())
        cam->GetPosition(camPos);
    const double plane = (ax == 2) ? z : (ax == 1) ? y : x;
    const double off = ((camPos[ax] >= plane) ? 1.0 : -1.0) * (s[ax] * 2.0 + 1.0);
    const double xc = (ax == 0) ? x + off : x;
    const double yc = (ax == 1) ? y + off : y;
    const double zc = (ax == 2) ? z + off : z;

    switch (m_kind)   // crosshair lines within this view's slice plane
    {
    case ViewKind::Axial:
        m_impl->chSrcV->SetPoint1(xc, b[2], zc); m_impl->chSrcV->SetPoint2(xc, b[3], zc);
        m_impl->chSrcH->SetPoint1(b[0], yc, zc); m_impl->chSrcH->SetPoint2(b[1], yc, zc);
        break;
    case ViewKind::Coronal:
        m_impl->chSrcV->SetPoint1(xc, yc, b[4]); m_impl->chSrcV->SetPoint2(xc, yc, b[5]);
        m_impl->chSrcH->SetPoint1(b[0], yc, zc); m_impl->chSrcH->SetPoint2(b[1], yc, zc);
        break;
    case ViewKind::Sagittal:
        m_impl->chSrcV->SetPoint1(xc, b[2], zc); m_impl->chSrcV->SetPoint2(xc, b[3], zc);
        m_impl->chSrcH->SetPoint1(xc, yc, b[4]); m_impl->chSrcH->SetPoint2(xc, yc, b[5]);
        break;
    default: break;
    }

    m_impl->chActH->SetVisibility(1);
    m_impl->chActV->SetVisibility(1);
    UpdateOverlay();
    m_impl->viewer->Render();
}

void CVtkRenderView::ClearCrosshair()
{
    if (!m_impl)
        return;
    if (m_impl->chActH) m_impl->chActH->SetVisibility(0);
    if (m_impl->chActV) m_impl->chActV->SetVisibility(0);
    if (m_impl->viewer) m_impl->viewer->Render();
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

    m_impl->hasVolume = true;
    UpdateOverlay();
    m_impl->viewer->GetRenderer()->ResetCamera();
    if (auto* cam = m_impl->viewer->GetRenderer()->GetActiveCamera())
        m_impl->refParallelScale = cam->GetParallelScale();   // this fit == 100% zoom
    m_impl->viewer->Render();
}

void CVtkRenderView::ShowVolumeRendering(vtkImageData* volume)
{
    if (!m_impl || volume == nullptr || m_kind != ViewKind::Volume3D)
        return;

    m_impl->image = volume;

    // Swap the 2D image viewer's renderer out for a dedicated 3D renderer.
    if (m_impl->volRenderer)
        m_impl->renderWindow->RemoveRenderer(m_impl->volRenderer);
    if (m_impl->viewer && m_impl->viewer->GetRenderer())
        m_impl->renderWindow->RemoveRenderer(m_impl->viewer->GetRenderer());

    // GPU/CPU volume ray casting (SmartVolumeMapper auto-selects the backend).
    m_impl->volMapper = vtkSmartPointer<vtkSmartVolumeMapper>::New();
    m_impl->volMapper->SetInputData(volume);
    m_impl->volMapper->SetBlendModeToComposite();

    // CT color transfer function: air->black, soft tissue->tan, bone->white.
    m_impl->volColor = vtkSmartPointer<vtkColorTransferFunction>::New();
    m_impl->volColor->AddRGBPoint(-1000.0, 0.00, 0.00, 0.00);
    m_impl->volColor->AddRGBPoint( -400.0, 0.20, 0.12, 0.08);
    m_impl->volColor->AddRGBPoint(   40.0, 0.75, 0.52, 0.42);
    m_impl->volColor->AddRGBPoint(  300.0, 0.95, 0.85, 0.75);
    m_impl->volColor->AddRGBPoint( 1200.0, 1.00, 1.00, 1.00);

    m_impl->volOpacity = vtkSmartPointer<vtkPiecewiseFunction>::New();   // filled by SetIsoValue

    auto prop = vtkSmartPointer<vtkVolumeProperty>::New();
    prop->SetColor(m_impl->volColor);
    prop->SetScalarOpacity(m_impl->volOpacity);
    prop->ShadeOn();
    prop->SetInterpolationTypeToLinear();
    prop->SetAmbient(0.3);
    prop->SetDiffuse(0.7);
    prop->SetSpecular(0.2);

    m_impl->volume3d = vtkSmartPointer<vtkVolume>::New();
    m_impl->volume3d->SetMapper(m_impl->volMapper);
    m_impl->volume3d->SetProperty(prop);

    m_impl->volRenderer = vtkSmartPointer<vtkRenderer>::New();
    m_impl->volRenderer->SetBackground(theme::kViewportBgR, theme::kViewportBgG, theme::kViewportBgB);
    m_impl->volRenderer->AddVolume(m_impl->volume3d);
    m_impl->volRenderer->AddViewProp(m_impl->annotation);   // keep the corner label
    m_impl->volRenderer->ResetCamera();
    m_impl->renderWindow->AddRenderer(m_impl->volRenderer);

    // 3D navigation (rotate / zoom / pan) instead of the 2D image style.
    auto style = vtkSmartPointer<vtkInteractorStyleTrackballCamera>::New();
    m_impl->interactor->SetInteractorStyle(style);

    // '+' / '-' shift the opacity ramp (click the panel to focus first).
    if (!m_impl->keyCmd)
    {
        m_impl->keyCmd = vtkSmartPointer<vtkCallbackCommand>::New();
        m_impl->keyCmd->SetCallback(&CVtkRenderView::On3DKeyEvent);
        m_impl->keyCmd->SetClientData(this);
        m_impl->interactor->AddObserver(vtkCommand::KeyPressEvent, m_impl->keyCmd);
    }

    m_impl->hasVolume = true;
    SetIsoValue(m_impl->densityCenter);   // builds the opacity ramp + label + renders
}

void CVtkRenderView::SetIsoValue(double v)
{
    if (!m_impl || !m_impl->volOpacity || m_kind != ViewKind::Volume3D)
        return;

    m_impl->densityCenter = std::max(-500.0, std::min(v, 1500.0));
    const double c = m_impl->densityCenter;

    // Opacity ramp: transparent below (c-250), ramping up so denser tissue shows.
    m_impl->volOpacity->RemoveAllPoints();
    m_impl->volOpacity->AddPoint(c - 250.0, 0.00);
    m_impl->volOpacity->AddPoint(c,          0.10);
    m_impl->volOpacity->AddPoint(c + 300.0,  0.55);
    m_impl->volOpacity->AddPoint(c + 800.0,  0.90);

    char label[72];
    std::snprintf(label, sizeof(label), "3D volume  center: %.0f HU  (+/-)", c);
    m_impl->annotation->SetText(2, label);

    if (m_impl->renderWindow)
        m_impl->renderWindow->Render();
}

void CVtkRenderView::On3DKeyEvent(vtkObject* /*caller*/, unsigned long /*eid*/,
                                  void* clientData, void* /*callData*/)
{
    auto* self = static_cast<CVtkRenderView*>(clientData);
    if (self == nullptr || !self->m_impl || !self->m_impl->interactor)
        return;

    const char* sym = self->m_impl->interactor->GetKeySym();
    if (sym == nullptr)
        return;

    const std::string key = sym;
    if (key == "plus" || key == "equal" || key == "KP_Add" || key == "Up")
        self->SetIsoValue(self->m_impl->densityCenter + 50.0);
    else if (key == "minus" || key == "underscore" || key == "KP_Subtract" || key == "Down")
        self->SetIsoValue(self->m_impl->densityCenter - 50.0);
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
