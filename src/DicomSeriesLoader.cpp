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
#include <utility>
#include <vector>

#include "dcmtk/config/osconfig.h"
#include "dcmtk/dcmdata/dctk.h"
#include "dcmtk/dcmdata/dcfilefo.h"
#include "dcmtk/dcmdata/dcdeftag.h"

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

} // namespace

vtkSmartPointer<vtkImageData> DicomSeriesLoader::Load(const CString& directory,
                                                      DicomVolumeMeta& meta,
                                                      CString& error)
{
    std::vector<SliceData> slices;
    int refRows = 0, refCols = 0;
    bool metaRead = false;

    CFileFind finder;
    BOOL more = finder.FindFile(directory + _T("\\*.*"));
    while (more)
    {
        more = finder.FindNextFile();
        if (finder.IsDirectory() || finder.IsDots())
            continue;

        const CStringA pathA(finder.GetFilePath());
        DcmFileFormat ff;
        if (ff.loadFile(pathA.GetString()).bad())
            continue;

        DcmDataset* ds = ff.getDataset();
        // Best-effort: bring compressed pixel data to native LE for array access.
        ds->chooseRepresentation(EXS_LittleEndianExplicit, nullptr);

        Uint16 r = 0, c = 0;
        if (ds->findAndGetUint16(DCM_Rows, r).bad() || ds->findAndGetUint16(DCM_Columns, c).bad())
            continue;

        if (!metaRead)
        {
            refRows = r;
            refCols = c;
            ReadMeta(ds, meta);
            metaRead = true;
        }

        SliceData sd;
        if (ReadSlice(ds, refRows, refCols, sd))
            slices.push_back(std::move(sd));
    }

    if (slices.empty())
    {
        error = _T("No readable (uncompressed 16-bit) DICOM slices found in the selected directory.");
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
