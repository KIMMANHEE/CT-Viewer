#include "pch.h"
#include "DicomSeriesLoader.h"

// Windows macro / C++ reconciliation before VTK + DCMTK C++ headers.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dcmtk/config/osconfig.h"
#include "dcmtk/dcmdata/dctk.h"
#include "dcmtk/dcmdata/dcfilefo.h"
#include "dcmtk/dcmdata/dcdeftag.h"
#include "dcmtk/dcmdata/dcrledrg.h"   // RLE decoder
#include "dcmtk/dcmjpeg/djdecode.h"   // JPEG decoders

#include <vtkImageData.h>
#include <vtkSmartPointer.h>

namespace {

struct SliceData
{
    double z = 0.0;
    long   instance = 0;
    std::vector<short> hu;   // Hounsfield Units, row-major (columns fastest)
};

CString ToCString(const OFString& s)
{
    return CString(s.c_str());
}

// Register decompression codecs once so compressed transfer syntaxes
// (JPEG / JPEG lossless / RLE) can be decoded (기획서 §3.1). JPEG-LS needs the
// dcmtk[charls] feature and is added later.
void EnsureCodecs()
{
    static bool done = false;
    if (done) return;
    DJDecoderRegistration::registerCodecs();     // dcmjpeg
    DcmRLEDecoderRegistration::registerCodecs(); // RLE
    done = true;
}

// Fetch item 0 of a nested sequence from an item; false if absent.
bool GetSeqItem(DcmItem* parent, const DcmTagKey& seqTag, DcmItem*& item)
{
    item = nullptr;
    return parent && parent->findAndGetSequenceItem(seqTag, item, 0).good() && item != nullptr;
}

// Per-frame rescale, falling back to shared functional group then top level.
void GetFrameRescale(DcmItem* frame, DcmItem* shared, DcmDataset* ds,
                     double& slope, double& intercept)
{
    slope = 1.0; intercept = 0.0;
    DcmItem* pvt = nullptr;
    if (GetSeqItem(frame, DCM_PixelValueTransformationSequence, pvt) ||
        GetSeqItem(shared, DCM_PixelValueTransformationSequence, pvt))
    {
        Float64 v;
        if (pvt->findAndGetFloat64(DCM_RescaleSlope, v).good())     slope = v;
        if (pvt->findAndGetFloat64(DCM_RescaleIntercept, v).good()) intercept = v;
    }
    else
    {
        Float64 v;
        if (ds->findAndGetFloat64(DCM_RescaleSlope, v).good())     slope = v;
        if (ds->findAndGetFloat64(DCM_RescaleIntercept, v).good()) intercept = v;
    }
}

// Per-frame slice z position (ImagePositionPatient[2]).
double GetFramePosZ(DcmItem* frame, DcmItem* shared, DcmDataset* ds)
{
    DcmItem* pp = nullptr;
    Float64 v = 0.0;
    if (GetSeqItem(frame, DCM_PlanePositionSequence, pp) ||
        GetSeqItem(shared, DCM_PlanePositionSequence, pp))
    {
        if (pp->findAndGetFloat64(DCM_ImagePositionPatient, v, 2).good()) return v;
    }
    else if (ds->findAndGetFloat64(DCM_ImagePositionPatient, v, 2).good())
    {
        return v;
    }
    return 0.0;
}

// Read patient / geometry metadata from the first usable dataset.
void ReadMeta(DcmDataset* ds, DicomVolumeMeta& m)
{
    OFString s;
    if (ds->findAndGetOFString(DCM_PatientName, s).good())       m.patientName = ToCString(s);
    if (ds->findAndGetOFString(DCM_PatientID, s).good())         m.patientId   = ToCString(s);
    if (ds->findAndGetOFString(DCM_PatientSex, s).good())        m.sex         = ToCString(s);
    if (ds->findAndGetOFString(DCM_PatientAge, s).good())        m.age         = ToCString(s);
    if (ds->findAndGetOFString(DCM_StudyDate, s).good())         m.studyDate   = ToCString(s);
    if (ds->findAndGetOFString(DCM_Modality, s).good())          m.modality    = ToCString(s);
    if (ds->findAndGetOFString(DCM_SeriesDescription, s).good()) m.seriesDesc  = ToCString(s);

    OFString man, mod;
    ds->findAndGetOFString(DCM_Manufacturer, man);
    ds->findAndGetOFString(DCM_ManufacturerModelName, mod);
    CString dev = ToCString(man);
    if (!mod.empty())
    {
        if (!dev.IsEmpty()) dev += _T(" ");
        dev += ToCString(mod);
    }
    m.device = dev;

    Float64 v = 0.0;
    // PixelSpacing = [row spacing (y), column spacing (x)]
    if (ds->findAndGetFloat64(DCM_PixelSpacing, v, 0).good()) m.spacingY = v;
    if (ds->findAndGetFloat64(DCM_PixelSpacing, v, 1).good()) m.spacingX = v;

    if (ds->findAndGetFloat64(DCM_SpacingBetweenSlices, v).good() && v > 1e-6) m.spacingZ = v;
    else if (ds->findAndGetFloat64(DCM_SliceThickness, v).good() && v > 1e-6)  m.spacingZ = v;

    if (ds->findAndGetFloat64(DCM_WindowCenter, v, 0).good()) m.windowLevel = v;
    if (ds->findAndGetFloat64(DCM_WindowWidth,  v, 0).good()) m.windowWidth = v;

    // Enhanced multiframe: geometry/window live in the Shared Functional Groups.
    DcmItem* shared = nullptr;
    if (ds->findAndGetSequenceItem(DCM_SharedFunctionalGroupsSequence, shared, 0).good() && shared)
    {
        DcmItem* pm = nullptr;
        if (GetSeqItem(shared, DCM_PixelMeasuresSequence, pm))
        {
            if (pm->findAndGetFloat64(DCM_PixelSpacing, v, 0).good()) m.spacingY = v;
            if (pm->findAndGetFloat64(DCM_PixelSpacing, v, 1).good()) m.spacingX = v;
            if (pm->findAndGetFloat64(DCM_SpacingBetweenSlices, v).good() && v > 1e-6) m.spacingZ = v;
            else if (pm->findAndGetFloat64(DCM_SliceThickness, v).good() && v > 1e-6)  m.spacingZ = v;
        }
        DcmItem* voi = nullptr;
        if (GetSeqItem(shared, DCM_FrameVOILUTSequence, voi))
        {
            if (voi->findAndGetFloat64(DCM_WindowCenter, v, 0).good()) m.windowLevel = v;
            if (voi->findAndGetFloat64(DCM_WindowWidth,  v, 0).good()) m.windowWidth = v;
        }
    }
}

// Decode one slice's pixels into HU. Returns false if it can't be read or the
// dimensions don't match the reference.
bool ReadSlice(DcmDataset* ds, int refRows, int refCols, SliceData& out)
{
    Uint16 rows = 0, cols = 0;
    if (ds->findAndGetUint16(DCM_Rows, rows).bad() ||
        ds->findAndGetUint16(DCM_Columns, cols).bad() || rows == 0 || cols == 0)
        return false;
    if (rows != refRows || cols != refCols)
        return false;

    Float64 slope = 1.0, intercept = 0.0;
    ds->findAndGetFloat64(DCM_RescaleSlope, slope);
    ds->findAndGetFloat64(DCM_RescaleIntercept, intercept);

    Uint16 pixelRep = 0;
    ds->findAndGetUint16(DCM_PixelRepresentation, pixelRep);
    const bool isSigned = (pixelRep == 1);

    const unsigned long npix = static_cast<unsigned long>(rows) * cols;
    const Uint16* pix = nullptr;
    unsigned long count = 0;
    if (ds->findAndGetUint16Array(DCM_PixelData, pix, &count).bad() || pix == nullptr || count < npix)
        return false;

    out.hu.resize(npix);
    for (unsigned long i = 0; i < npix; ++i)
    {
        const double raw = isSigned ? static_cast<double>(static_cast<Sint16>(pix[i]))
                                    : static_cast<double>(pix[i]);
        double hu = raw * slope + intercept;
        if (hu > 32767.0) hu = 32767.0;
        else if (hu < -32768.0) hu = -32768.0;
        out.hu[i] = static_cast<short>(std::lround(hu));
    }

    Float64 zpos = 0.0;
    if (ds->findAndGetFloat64(DCM_ImagePositionPatient, zpos, 2).good())
        out.z = zpos;
    Sint32 inst = 0;
    if (ds->findAndGetSint32(DCM_InstanceNumber, inst).good())
        out.instance = inst;
    return true;
}

// Enhanced multiframe CT: one file holds many frames, with per-frame geometry
// in the Per-Frame Functional Groups Sequence (기획서 §7). Append every frame
// as its own SliceData.
bool ReadMultiframe(DcmDataset* ds, int nframes, int rows, int cols,
                    std::vector<SliceData>& out)
{
    if (rows <= 0 || cols <= 0 || nframes <= 0)
        return false;

    Uint16 pixelRep = 0;
    ds->findAndGetUint16(DCM_PixelRepresentation, pixelRep);
    const bool isSigned = (pixelRep == 1);

    const unsigned long framePix = static_cast<unsigned long>(rows) * cols;
    const Uint16* pix = nullptr;
    unsigned long count = 0;
    if (ds->findAndGetUint16Array(DCM_PixelData, pix, &count).bad() || pix == nullptr)
        return false;
    if (count < framePix * static_cast<unsigned long>(nframes))
        return false;

    DcmItem* shared = nullptr;
    ds->findAndGetSequenceItem(DCM_SharedFunctionalGroupsSequence, shared, 0);

    DcmSequenceOfItems* perFrame = nullptr;
    ds->findAndGetSequence(DCM_PerFrameFunctionalGroupsSequence, perFrame);

    for (int f = 0; f < nframes; ++f)
    {
        DcmItem* frame = (perFrame && static_cast<unsigned long>(f) < perFrame->card())
                             ? perFrame->getItem(f) : nullptr;

        double slope = 1.0, intercept = 0.0;
        GetFrameRescale(frame, shared, ds, slope, intercept);
        const double z = GetFramePosZ(frame, shared, ds);

        SliceData sd;
        sd.z = z;
        sd.instance = f;
        sd.hu.resize(framePix);
        const Uint16* fp = pix + static_cast<size_t>(f) * framePix;
        for (unsigned long i = 0; i < framePix; ++i)
        {
            const double raw = isSigned ? static_cast<double>(static_cast<Sint16>(fp[i]))
                                        : static_cast<double>(fp[i]);
            double hu = raw * slope + intercept;
            if (hu > 32767.0) hu = 32767.0;
            else if (hu < -32768.0) hu = -32768.0;
            sd.hu[i] = static_cast<short>(std::lround(hu));
        }
        out.push_back(std::move(sd));
    }
    return true;
}

} // namespace

void DicomSeriesLoader::ScanDirectory(const CString& directory, std::vector<SeriesEntry>& out)
{
    out.clear();
    std::map<std::string, size_t> uidToIndex;

    CFileFind finder;
    BOOL more = finder.FindFile(directory + _T("\\*.*"));
    while (more)
    {
        more = finder.FindNextFile();
        if (finder.IsDirectory() || finder.IsDots())
            continue;

        const CString path = finder.GetFilePath();
        const CStringA pathA(path);
        DcmFileFormat ff;
        // Read metadata only (stop before pixel data) for a fast scan.
        if (ff.loadFileUntilTag(pathA.GetString(), EXS_Unknown, EGL_noChange,
                                DCM_MaxReadLength, ERM_autoDetect, DCM_PixelData).bad())
            continue;

        DcmDataset* ds = ff.getDataset();
        Uint16 r = 0, c = 0;
        if (ds->findAndGetUint16(DCM_Rows, r).bad() || ds->findAndGetUint16(DCM_Columns, c).bad())
            continue;   // not an image

        OFString uid;
        ds->findAndGetOFString(DCM_SeriesInstanceUID, uid);
        const std::string key = uid.c_str();

        size_t idx;
        auto it = uidToIndex.find(key);
        if (it == uidToIndex.end())
        {
            SeriesEntry e;
            e.seriesUID = ToCString(uid);
            OFString s;
            if (ds->findAndGetOFString(DCM_SeriesDescription, s).good()) e.description = ToCString(s);
            if (ds->findAndGetOFString(DCM_Modality, s).good())          e.modality    = ToCString(s);
            e.rows = r;
            e.cols = c;
            idx = out.size();
            out.push_back(std::move(e));
            uidToIndex[key] = idx;
        }
        else
        {
            idx = it->second;
        }

        out[idx].files.push_back(path);
        Sint32 nf = 1;
        ds->findAndGetSint32(DCM_NumberOfFrames, nf);
        out[idx].imageCount += (nf > 1 ? nf : 1);
    }
}

vtkSmartPointer<vtkImageData> DicomSeriesLoader::Load(const CString& directory,
                                                      DicomVolumeMeta& meta,
                                                      CString& error)
{
    std::vector<SeriesEntry> series;
    ScanDirectory(directory, series);
    if (series.empty())
    {
        error = _T("No readable DICOM series found in the selected directory.");
        return nullptr;
    }
    // Default to the largest series (most images).
    size_t best = 0;
    for (size_t i = 1; i < series.size(); ++i)
        if (series[i].imageCount > series[best].imageCount) best = i;
    return LoadSeries(series[best].files, meta, error);
}

vtkSmartPointer<vtkImageData> DicomSeriesLoader::LoadSeries(const std::vector<CString>& files,
                                                           DicomVolumeMeta& meta,
                                                           CString& error)
{
    EnsureCodecs();   // so compressed (JPEG/RLE) pixel data can be decoded

    std::vector<SliceData> slices;
    int refRows = 0, refCols = 0;
    bool metaRead = false;

    for (const CString& path : files)
    {
        const CStringA pathA(path);
        DcmFileFormat ff;
        if (ff.loadFile(pathA.GetString()).bad())
            continue;

        DcmDataset* ds = ff.getDataset();
        // Best-effort: bring compressed pixel data to native LE for array access.
        ds->chooseRepresentation(EXS_LittleEndianExplicit, nullptr);

        Uint16 r = 0, c = 0;
        if (ds->findAndGetUint16(DCM_Rows, r).bad() || ds->findAndGetUint16(DCM_Columns, c).bad())
            continue;

        Sint32 nframes = 1;
        ds->findAndGetSint32(DCM_NumberOfFrames, nframes);   // absent -> stays 1

        if (!metaRead)
        {
            refRows = r;
            refCols = c;
            ReadMeta(ds, meta);
            metaRead = true;
        }

        if (nframes > 1)
        {
            if (r == refRows && c == refCols)
                ReadMultiframe(ds, nframes, r, c, slices);
        }
        else
        {
            SliceData sd;
            if (ReadSlice(ds, refRows, refCols, sd))
                slices.push_back(std::move(sd));
        }
    }

    if (slices.empty())
    {
        error = _T("No readable DICOM slices found in the selected series.");
        return nullptr;
    }

    std::sort(slices.begin(), slices.end(), [](const SliceData& a, const SliceData& b) {
        if (a.z != b.z) return a.z < b.z;
        return a.instance < b.instance;
    });

    const int nz = static_cast<int>(slices.size());
    if (nz >= 2)
    {
        const double d = std::fabs(slices[1].z - slices[0].z);
        if (d > 1e-6) meta.spacingZ = d;
    }
    if (meta.spacingZ <= 1e-6) meta.spacingZ = 1.0;

    meta.width  = refCols;
    meta.height = refRows;
    meta.slices = nz;

    auto vol = vtkSmartPointer<vtkImageData>::New();
    vol->SetDimensions(refCols, refRows, nz);
    vol->SetSpacing(meta.spacingX, meta.spacingY, meta.spacingZ);
    vol->SetOrigin(0.0, 0.0, 0.0);
    vol->AllocateScalars(VTK_SHORT, 1);

    short* dst = static_cast<short*>(vol->GetScalarPointer());
    const size_t perSlice = static_cast<size_t>(refRows) * refCols;
    for (int k = 0; k < nz; ++k)
        std::memcpy(dst + static_cast<size_t>(k) * perSlice, slices[k].hu.data(), perSlice * sizeof(short));

    vol->Modified();
    return vol;
}
