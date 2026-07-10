#include "pch.h"
#include "CTViewerApp.h"
#include "CTViewerDoc.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

IMPLEMENT_DYNCREATE(CCTViewerDoc, CDocument)

BEGIN_MESSAGE_MAP(CCTViewerDoc, CDocument)
END_MESSAGE_MAP()

BOOL CCTViewerDoc::OnNewDocument()
{
    if (!CDocument::OnNewDocument())
        return FALSE;
    return TRUE;
}
