//{{NO_DEPENDENCIES}}
// Resource IDs for the CT DICOM Viewer.

#define IDR_MAINFRAME                   128
#define IDD_ABOUTBOX                    100

// --- Custom command IDs (menu / toolbar) ---
#define ID_FILE_OPEN_DICOM              32771   // open a DICOM directory / series
#define ID_VIEW_LAYOUT_3               32772   // 3-split layout
#define ID_VIEW_LAYOUT_4               32773   // 4-split layout (adds 3D panel)
#define ID_VIEW_PATIENTPANEL           32774   // toggle left patient/series panel
#define ID_VIEW_MEASUREPANEL           32778   // right measurements panel
#define ID_VIEW_CROSSHAIR              32779   // crosshair sync mode
#define ID_MEASURE_LENGTH              32775   // distance (mm) tool
#define ID_MEASURE_HU                  32776   // HU probe tool
#define ID_MEASURE_CLEAR               32777   // clear all measurements

// --- Status-bar indicator panes (기획서 §5 상태바) ---
// IDs sit past the standard AFX indicator block (0xE700-0xE70x) to avoid clashes.
#define ID_INDICATOR_POS               0xE720   // "X:.. Y:.."
#define ID_INDICATOR_HU                0xE721   // "HU:.."
#define ID_INDICATOR_ZOOM              0xE722   // "Zoom:..%"
#define ID_INDICATOR_WLWW              0xE723   // "WL/WW"
#define ID_INDICATOR_MODE              0xE724   // mouse mode

// --- Left panel child controls ---
#define IDC_PATIENT_INFO_LIST          1001
#define IDC_SERIES_LIST                1002

#ifndef IDC_STATIC
#define IDC_STATIC                      (-1)
#endif

// Next default values for new objects
#ifdef APSTUDIO_INVOKED
#ifndef APSTUDIO_READONLY_SYMBOLS
#define _APS_NEXT_RESOURCE_VALUE        129
#define _APS_NEXT_COMMAND_VALUE         32778
#define _APS_NEXT_CONTROL_VALUE         1003
#define _APS_NEXT_SYMED_VALUE           101
#endif
#endif
