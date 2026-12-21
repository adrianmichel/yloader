///////////////////////////////////////////////////////////////////////////////
// ReportCtrl.cpp
//
// CYReportCtrl, a CListCtrl derived class that is specialized on "Report View"
// style. 
//
// Features:
//
// 1, Item sorting by clicking on column header.
// 2, Sub-item text edit.
// 3, Item repositioning.
// 4, Customizing checkbox styles, including "single" and "disabled".
// 5, Sending a message to parent window when user clicks on a checkbox.
// 6, Convenient item insertion, deletion, moving, and sub-item text changing.
// 7, Sub-item images and color
// 8, And much more... 
//
// This code may be used in compiled form in any way you desire. This file may be
// redistributed unmodified by any means PROVIDING it is not sold for profit without
// the authors written consent, and providing that this notice and the authors name 
// is included. If the source code in  this file is used in any commercial application 
// then acknowledgement must be made to the author of this file .
//
// This file is provided "as is" with no expressed or implied warranty.
//
// Written by Bin Liu (abinn32@yahoo.com)
//
// History
//
// Nov. 26, 2003 - Initial release.
// Dec. 03, 2003 - Fixed a bug in "EndEdit" where item text were not preperly committed.
//               - Completed the implementation of the "Sort-Separator" feature.
// Jan. 01, 2004 - Fixed a bug in "SetItemData".
//               - Added message "WM_EDIT_COMMITTED" which is sent to the parent window
//                 when an item text editing is committed.
//               - Fixed a bug in "SetItemText"(double type).
//               - Fixed a bug where item sorting does not work properly when there
//                 are multiple CYReportCtrl objects on same window.
//
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ReportCtrl.h"
#include <afxtempl.h>

using namespace yloader;

using ::CYReportCtrl;

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

#if defined(max)
#undef max
#endif

#if defined(min)
#undef min
#endif

// Below styles MUST be present in a report ctrl
#define MUST_STYLE \
  (WS_CHILD | WS_VISIBLE | WS_HSCROLL | WS_VSCROLL | LVS_REPORT)
#define MUST_EX_STYLE (LVS_EX_FULLROWSELECT | LVS_EX_SUBITEMIMAGES)

// Below styles MUST NOT be present in a report ctrl
#define MUST_NOT_STYLE \
  (LVS_EDITLABELS | LVS_ICON | LVS_SMALLICON | LVS_LIST | LVS_NOSCROLL)
#define MUST_NOT_EX_STYLE (0)

struct ROWINFO {
  LPARAM dwData;
  DWORD dwStates;
  CArray<int, int> aImages;
  CStringArray aTexts;
};

//////////////////////////////////////////////////////////////////////////
// CItemData class is used for store extra information
//////////////////////////////////////////////////////////////////////////
class CItemData {
 public:
  CItemData() { dwData = 0; }
  void InsertColumn(int nColumn);
  void DeleteColumn(int nColumn);
  LPARAM dwData;  // The actual 32-bit user data stores here
  CArray<COLORREF, COLORREF> aTextColors;  // Sub item text colors
  CArray<COLORREF, COLORREF> aBkColors;    // Sub item backgroud colors
};

void CItemData::InsertColumn(int nColumn) {
  aTextColors.InsertAt(nColumn, ::GetSysColor(COLOR_WINDOWTEXT));
  aBkColors.InsertAt(nColumn, ::GetSysColor(COLOR_WINDOW));
}

void CItemData::DeleteColumn(int nColumn) {
  aTextColors.RemoveAt(nColumn);
  aBkColors.RemoveAt(nColumn);
}

///////////////////////////////////////////////////////////////////////
// A set of functions used for item text format determining
///////////////////////////////////////////////////////////////////////
namespace _ITEM_COMPARE_FUNCS {
BOOL _IsDecNumber(const CString& str, double& f);
int _DecNumberCompare(double f1, double f2);
BOOL _IsHexNumber(const CString& str, DWORD& dw);
int _HexNumberCompare(DWORD dw1, DWORD dw2);
BOOL _IsDate(const CString& str, COleDateTime& date);
int _DateCompare(const COleDateTime& date1, const COleDateTime& date2);
};  // namespace _ITEM_COMPARE_FUNCS

BOOL _ITEM_COMPARE_FUNCS::_IsDecNumber(const CString& str, double& f) {
  if (str.IsEmpty()) return FALSE;

  LPTSTR p;
  f = _tcstod(str, &p);
  return (*p == _T('\0') || (*p == _T('%') && p[1] == _T('\0')));
}

int _ITEM_COMPARE_FUNCS::_DecNumberCompare(double f1, double f2) {
  if (f1 < f2) return -1;

  if (f1 > f2) return 1;

  return 0;
}

BOOL _ITEM_COMPARE_FUNCS::_IsHexNumber(const CString& str, DWORD& dw) {
  if (str.IsEmpty()) return FALSE;

  LPTSTR p;
  dw = _tcstoul(str, &p, 16);
  return *p == _T('\0');
}

int _ITEM_COMPARE_FUNCS::_HexNumberCompare(DWORD dw1, DWORD dw2) {
  if (dw1 > dw2) return 1;

  if (dw1 < dw2) return -1;

  return 0;
}

BOOL _ITEM_COMPARE_FUNCS::_IsDate(const CString& str, COleDateTime& date) {
  return date.ParseDateTime(str);
}

int _ITEM_COMPARE_FUNCS::_DateCompare(const COleDateTime& date1,
                                      const COleDateTime& date2) {
  if (date1 < date2) return -1;

  if (date1 > date2) return 1;

  return 0;
}

/////////////////////////////////////////////////////////////////////////////
// CYReportCtrl Implementation
/////////////////////////////////////////////////////////////////////////////
::CYReportCtrl::CYReportCtrl() : m_pWndEdit(NULL) {
  m_pWndEdit = new CEdit;
  VERIFY(m_pWndEdit != NULL);
  m_pszSeparator = NULL;
  m_bAllowEdit = FALSE;
  m_ptEditting.x = -1;
  m_ptEditting.y = -1;
  m_nChkStyle = RC_CHKBOX_NORMAL;
  m_dwPrevEditFmt = ES_LEFT;
  m_nSortCol = -1;
  m_bSortAscending = TRUE;
}

::CYReportCtrl::~CYReportCtrl() {
  if (m_pszSeparator != NULL) delete[] m_pszSeparator;

  if (m_pWndEdit != NULL) delete m_pWndEdit;
}

BEGIN_MESSAGE_MAP(CYReportCtrl, CListCtrl)
//{{AFX_MSG_MAP(CYReportCtrl)
ON_NOTIFY_REFLECT(LVN_COLUMNCLICK, OnColumnclick)
ON_WM_LBUTTONDOWN()
ON_WM_CREATE()
ON_WM_DESTROY()
ON_WM_LBUTTONDBLCLK()
ON_WM_MBUTTONDOWN()
ON_WM_MBUTTONDBLCLK()
ON_WM_RBUTTONDOWN()
ON_WM_RBUTTONDBLCLK()
ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, OnCustomDraw)
ON_WM_NCPAINT()
//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CYReportCtrl message handlers
void CYReportCtrl::OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult) {
  LPNMLVCUSTOMDRAW lplvcd = (LPNMLVCUSTOMDRAW)pNMHDR;
  const COLORREF GRID_COLOR = RGB(200, 200, 200);
  const COLORREF STRIPE_COLOR = RGB(245, 245, 245);

  switch (lplvcd->nmcd.dwDrawStage) {
  case CDDS_PREPAINT:
    *pResult = CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    break;

  case CDDS_ITEMPREPAINT:
    *pResult = CDRF_NOTIFYSUBITEMDRAW;
    break;

  case CDDS_ITEMPREPAINT | CDDS_SUBITEM: {
    CItemData* p = reinterpret_cast<CItemData*>(
      CListCtrl::GetItemData(lplvcd->nmcd.dwItemSpec));
    ASSERT(p != NULL);
    ASSERT(lplvcd->iSubItem >= 0 &&
      lplvcd->iSubItem < p->aTextColors.GetSize());
    COLORREF bk = p->aBkColors[lplvcd->iSubItem];
    if (bk == ::GetSysColor(COLOR_WINDOW) && (lplvcd->nmcd.dwItemSpec & 1))
      bk = STRIPE_COLOR;
    lplvcd->clrText = p->aTextColors[lplvcd->iSubItem];
    lplvcd->clrTextBk = bk;
    *pResult = CDRF_DODEFAULT;
    break;
  }

    case CDDS_POSTPAINT: {
      CDC* pDC = CDC::FromHandle(lplvcd->nmcd.hdc);
      CRect client, hdr, rc;
      GetClientRect(&client);
      GetHeaderCtrl()->GetWindowRect(&hdr);
      ScreenToClient(&hdr);

      const int count = GetItemCount();
      const int top = count > 0 ? GetTopIndex() : 0;
      int rowH = m_nRowHeight;
      int y0 = hdr.bottom;
      if (count > 0 && CListCtrl::GetItemRect(top, &rc, LVIR_BOUNDS)) {
        rowH = rc.Height();
        y0 = rc.top;
      }

      // Column edges
      const int n = GetColumnCount();
      std::vector<int> edges;
      int x = -GetScrollPos(SB_HORZ);
      if (n > 0) {
        std::vector<int> order(n);
        GetColumnOrderArray(order.data(), n);
        for (int i = 0; i < n; ++i) {
          x += GetColumnWidth(order[i]);
          edges.push_back(x);
        }
      }
      const int colsEnd = x;

      // Stripes: empty rows get the full width; real rows only need the
      // area right of the last column (their cells are painted above)
      if (rowH > 0) {
        int idx = top;
        for (int y = y0; y < client.bottom; y += rowH, ++idx) {
          if (!(idx & 1)) continue;
          const int left = idx < count ? colsEnd : client.left;
          if (left < client.right)
            pDC->FillSolidRect(left, y, client.right - left, rowH, STRIPE_COLOR);
        }
      }

      CPen pen(PS_SOLID, 1, GRID_COLOR);
      CPen* pOld = pDC->SelectObject(&pen);

      // Horizontal row lines
      if (rowH > 0) {
        for (int y = y0 + rowH; y <= client.bottom; y += rowH) {
          pDC->MoveTo(client.left, y - 1);
          pDC->LineTo(client.right, y - 1);
        }
      }

      // Vertical column lines, none after the last column
      for (size_t i = 0; i + 1 < edges.size(); ++i) {
        pDC->MoveTo(edges[i] - 1, hdr.bottom);
        pDC->LineTo(edges[i] - 1, client.bottom);
      }

      pDC->SelectObject(pOld);
      *pResult = CDRF_DODEFAULT;
      break;
    }

  default:
    *pResult = CDRF_DODEFAULT;
    break;
  }
}

void CYReportCtrl::EnableFitLastColumn() {
  m_bFitLastColumn = true;
  FitLastColumn();
}

// Client width, minus a vertical scrollbar if one isn't showing yet, so the
// total stays the same before and after the list fills up
int CYReportCtrl::GetAvailableWidth() const {
  CRect rc;
  GetClientRect(&rc);
  int w = rc.Width();
  if (!(GetStyle() & WS_VSCROLL))
    w -= ::GetSystemMetricsForDpi(SM_CXVSCROLL, ::GetDpiForWindow(m_hWnd));
  return w;
}

int CYReportCtrl::GetMinLastColumnWidth() const {
  return ::MulDiv(60, ::GetDpiForWindow(m_hWnd), 96);
}

void CYReportCtrl::FitLastColumn() {
  CHeaderCtrl* pHdr = CListCtrl::GetHeaderCtrl();
  const int n = pHdr ? pHdr->GetItemCount() : 0;
  if (n < 1 || m_bFitting) return;
  const int last = pHdr->OrderToIndex(n - 1);

  int others = 0;
  for (int i = 0; i < n; ++i)
    if (i != last) others += GetColumnWidth(i);

  m_bFitting = true;
  SetColumnWidth(last, max(GetAvailableWidth() - others, GetMinLastColumnWidth()));
  m_bFitting = false;
}

// The header sends its notifications to its parent, which is this list
BOOL CYReportCtrl::OnNotify(WPARAM wParam, LPARAM lParam, LRESULT* pResult) {
  NMHDR* nm = reinterpret_cast<NMHDR*>(lParam);
  CHeaderCtrl* pHdr = CListCtrl::GetHeaderCtrl();
  if (!pHdr || nm->hwndFrom != pHdr->m_hWnd)
    return CListCtrl::OnNotify(wParam, lParam, pResult);

  if (nm->code == NM_CUSTOMDRAW) {
    *pResult = DrawHeader(reinterpret_cast<LPNMCUSTOMDRAW>(lParam));
    return TRUE;
  }

  if (m_bFitLastColumn && !m_bFitting) {
    NMHEADER* nh = reinterpret_cast<NMHEADER*>(lParam);
    const int n = pHdr->GetItemCount();
    const int last = n > 0 ? pHdr->OrderToIndex(n - 1) : -1;

    switch (nm->code) {
      // The last column only fills the leftover space: don't let the user
      // drag or double-click its right edge
    case HDN_BEGINTRACKA:
    case HDN_BEGINTRACKW:
    case HDN_DIVIDERDBLCLICKA:
    case HDN_DIVIDERDBLCLICKW:
      if (nh->iItem == last) {
        *pResult = TRUE;
        return TRUE;
      }
      break;

      // Stop another column from growing so far that the last one would
      // drop below its minimum width
    case HDN_ITEMCHANGINGA:
    case HDN_ITEMCHANGINGW:
      if (nh->iItem != last && nh->pitem && (nh->pitem->mask & HDI_WIDTH)) {
        int fixed = 0;
        for (int i = 0; i < n; ++i)
          if (i != last && i != nh->iItem) fixed += GetColumnWidth(i);
        const int maxW = GetAvailableWidth() - fixed - GetMinLastColumnWidth();
        if (nh->pitem->cxy > maxW) {
          *pResult = TRUE;  // refuse this change
          return TRUE;
        }
      }
      break;

      // After another column changes, resize the last one to fill the rest
    case HDN_ITEMCHANGEDA:
    case HDN_ITEMCHANGEDW:
      if (nh->iItem != last && nh->pitem && (nh->pitem->mask & HDI_WIDTH)) {
        const BOOL r = CListCtrl::OnNotify(wParam, lParam, pResult);
        FitLastColumn();
        return r;
      }
      break;
    }
  }
  return CListCtrl::OnNotify(wParam, lParam, pResult);
}
void CYReportCtrl::OnNcPaint() {
  Default();  // scrollbars and the standard frame

  const COLORREF BORDER = RGB(130, 135, 140);
  CWindowDC dc(this);
  CRect rc;
  GetWindowRect(&rc);
  rc.OffsetRect(-rc.left, -rc.top);

  // Outer 1 px frame
  dc.Draw3dRect(rc, BORDER, BORDER);

  // A sunken (client edge) border is 2 px wide; cover the inner ring too
  if (GetExStyle() & WS_EX_CLIENTEDGE) {
    rc.DeflateRect(1, 1);
    dc.Draw3dRect(rc, BORDER, BORDER);
  }
}

LRESULT CYReportCtrl::DrawHeader(LPNMCUSTOMDRAW cd) {
  const COLORREF HDR_BG = RGB(214, 228, 245);
  const COLORREF HDR_PRESSED = RGB(190, 211, 238);
  const COLORREF HDR_TEXT = RGB(20, 40, 70);
  const COLORREF HDR_SEP = RGB(170, 192, 222);
  const COLORREF HDR_BORDER = RGB(0, 103, 192);   // Windows blue

  CHeaderCtrl* pHdr = CListCtrl::GetHeaderCtrl();
  CDC* pDC = CDC::FromHandle(cd->hdc);

  switch (cd->dwDrawStage) {
  case CDDS_PREPAINT:
    return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;

  case CDDS_ITEMPREPAINT: {
    if (!m_headerFont.GetSafeHandle()) {
      CFont* pBase = pHdr->GetFont() ? pHdr->GetFont() : GetFont();
      LOGFONT lf;
      pBase->GetLogFont(&lf);
      lf.lfWeight = FW_SEMIBOLD;
      m_headerFont.CreateFontIndirect(&lf);
    }

    CRect rc(cd->rc);
    pDC->FillSolidRect(rc, (cd->uItemState & CDIS_SELECTED) ? HDR_PRESSED : HDR_BG);
    // Separator on the right, except after the last column
    if (pHdr->OrderToIndex(pHdr->GetItemCount() - 1) != (int)cd->dwItemSpec) {
      pDC->FillSolidRect(rc.right - 1, rc.top + 4, 1, rc.Height() - 8, HDR_SEP);
    }
    TCHAR text[256] = { 0 };
    HDITEM hi = {};
    hi.mask = HDI_TEXT | HDI_FORMAT;
    hi.pszText = text;
    hi.cchTextMax = _countof(text);
    pHdr->GetItem((int)cd->dwItemSpec, &hi);

    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX;
    if (hi.fmt & HDF_CENTER) fmt |= DT_CENTER;
    else if (hi.fmt & HDF_RIGHT) fmt |= DT_RIGHT;
    else fmt |= DT_LEFT;

    CRect rcText = rc;
    rcText.DeflateRect(6, 0, 6, 2);  // leave room for the bottom border
    CFont* pOldFont = pDC->SelectObject(&m_headerFont);
    pDC->SetBkMode(TRANSPARENT);
    pDC->SetTextColor(HDR_TEXT);
    pDC->DrawText(text, -1, rcText, fmt);
    pDC->SelectObject(pOldFont);
    return CDRF_SKIPDEFAULT;
  }

  case CDDS_POSTPAINT: {
    CRect client;
    pHdr->GetClientRect(&client);
    int right = client.left;
    const int n = pHdr->GetItemCount();
    if (n > 0) {
      CRect last;
      pHdr->GetItemRect(pHdr->OrderToIndex(n - 1), &last);
      right = last.right;
    }
    if (right < client.right)
      pDC->FillSolidRect(right, client.top, client.right - right, client.Height(), HDR_BG);
    pDC->FillSolidRect(client.left, client.bottom - 2, client.Width(), 2, HDR_BORDER);
    return CDRF_DODEFAULT;
  }
  }
  return CDRF_DODEFAULT;
}
void CYReportCtrl::MeasureRowHeight() {
  // Call after columns and image list are set, while the list is empty.
  // Uses the CListCtrl base calls so no CItemData is allocated.
  const int i = CListCtrl::InsertItem(0, _T(""));
  CRect rc;
  if (i >= 0) {
    if (CListCtrl::GetItemRect(i, &rc, LVIR_BOUNDS)) m_nRowHeight = rc.Height();
    CListCtrl::DeleteItem(i);
  }
}

void CYReportCtrl::OnColumnclick(NMHDR* pNMHDR, LRESULT* pResult) {
  NM_LISTVIEW* pNMListView = (NM_LISTVIEW*)pNMHDR;
  // TODO: Add your control notification handler code here
  const int COL = pNMListView->iSubItem;
  SortItems(COL, COL == m_nSortCol ? !m_bSortAscending : TRUE);
  *pResult = 0;
}

void CYReportCtrl::OnLButtonDown(UINT nFlags, CPoint point) {
  // TODO: Add your message handler code here and/or call default
  _MouseClkMonitor(WM_LBUTTONDOWN, nFlags, point, TRUE);
}

void CYReportCtrl::OnLButtonDblClk(UINT nFlags, CPoint point) {
  // TODO: Add your message handler code here and/or call default
  _MouseClkMonitor(WM_LBUTTONDBLCLK, nFlags, point, TRUE);
}

void CYReportCtrl::OnMButtonDown(UINT nFlags, CPoint point) {
  // TODO: Add your message handler code here and/or call default
  _MouseClkMonitor(WM_MBUTTONDOWN, nFlags, point, FALSE);
}

void CYReportCtrl::OnMButtonDblClk(UINT nFlags, CPoint point) {
  // TODO: Add your message handler code here and/or call default
  _MouseClkMonitor(WM_MBUTTONDBLCLK, nFlags, point, FALSE);
}

void CYReportCtrl::OnRButtonDown(UINT nFlags, CPoint point) {
  // TODO: Add your message handler code here and/or call default
  _MouseClkMonitor(WM_RBUTTONDOWN, nFlags, point, FALSE);
}

void CYReportCtrl::OnRButtonDblClk(UINT nFlags, CPoint point) {
  // TODO: Add your message handler code here and/or call default
  _MouseClkMonitor(WM_RBUTTONDBLCLK, nFlags, point, FALSE);
}

int CYReportCtrl::OnCreate(LPCREATESTRUCT lpCreateStruct) {
  lpCreateStruct->style &= ~MUST_NOT_STYLE;
  lpCreateStruct->style |= MUST_STYLE;
  if (CListCtrl::OnCreate(lpCreateStruct) == -1) return -1;

  DWORD dwStyle;
  dwStyle = SendMessage(LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0);
  dwStyle |= LVS_EX_FLATSB | LVS_EX_SUBITEMIMAGES;
  SendMessage(LVM_SETEXTENDEDLISTVIEWSTYLE, 0, dwStyle);

  // TODO: Add your specialized creation code here
  SetExtendedStyle(GetExtendedStyle());
  ASSERT(GetHeaderCtrl() != NULL);
  return 0;
}

void CYReportCtrl::OnDestroy() {
  DeleteAllItems();
  m_pWndEdit->DestroyWindow();
  m_imgList.DeleteImageList();
  m_headerImgList.DeleteImageList();
  CListCtrl::OnDestroy();
  // TODO: Add your message handler code here
}

BOOL CYReportCtrl::_IsValidIndex(int nIndex) const {
  return nIndex >= 0 && nIndex < CListCtrl::GetItemCount();
}

// the heading text is in the format of
// "text,width,format;text,width,format;..."
BOOL CYReportCtrl::SetColumnHeader(const CString& strHeadings) {
  DeleteAllItems();
  DeleteAllColumns();
  EndEdit(TRUE);
  BOOL bInserted = FALSE;
  CStringArray aLong, aShort;
  _StringSplit(strHeadings, aLong, _T(';'));
  for (int i = 0; i < aLong.GetSize(); i++) {
    _StringSplit(aLong[i], aShort, _T(','));
    if (aShort.GetSize() > 0) {
      const int WIDTH = aShort.GetSize() > 1 ? _ttoi(aShort[1]) : 100;
      int nFormat = aShort.GetSize() > 2 ? _ttoi(aShort[2]) : 0;

      if (nFormat == 1)
        nFormat = LVCFMT_CENTER;
      else if (nFormat == 2)
        nFormat = LVCFMT_RIGHT;
      else
        nFormat = LVCFMT_LEFT;

      bInserted |=
          (InsertColumn(GetColumnCount(), aShort[0], nFormat, WIDTH) >= 0);
    }
  }
  return bInserted;
}

int CYReportCtrl::InsertItem(int nIndex, LPCTSTR lpText) {
  EndEdit(TRUE);
  _UnsetSortedColumn();
  const int IDX = CListCtrl::InsertItem(nIndex, lpText);
  if (IDX >= 0) _AllocItemMemory(IDX);
  return IDX;
}

BOOL CYReportCtrl::DeleteItem(int nItem, BOOL bSelectNextItem) {
  EndEdit(m_ptEditting.x != nItem);

  if (bSelectNextItem) SetItemStates(nItem + 1, RC_ITEM_SELECTED);

  _FreeItemMemory(nItem);
  return CListCtrl::DeleteItem(nItem);
}

int CYReportCtrl::DeleteAllItems(DWORD dwStates) {
  EndEdit(FALSE);
  int nItemCount = CListCtrl::GetItemCount();
  if (dwStates & RC_ITEM_ALL) {
    LockWindowUpdate();
    for (int i = 0; i < nItemCount; i++) _FreeItemMemory(i);
    CListCtrl::DeleteAllItems();
    UnlockWindowUpdate();
    return nItemCount;
  }

  int nDelCount = 0;
  LockWindowUpdate();

  for (int i = 0; i < nItemCount; i++) {
    if (ExamItemStates(i, dwStates)) {
      DeleteItem(i--);
      nItemCount--;
      nDelCount++;
    }
  }
  UnlockWindowUpdate();
  return nDelCount;
}

void CYReportCtrl::SortItems(int nColumn, BOOL bAscending) {
  EndEdit(TRUE);
  if (nColumn < 0 || nColumn >= GetColumnCount() || !IsSortable()) return;

  // do the sorting
  m_nSortCol = nColumn;
  m_bSortAscending = bAscending;

  BOOL bEnd = FALSE;
  int nSep1 = -1;
  int nSep2 = _FindSeparator(-1, nColumn);
  do {
    if (nSep2 < 0) {
      nSep2 = GetItemCount();
      bEnd = TRUE;
    }
    _PartialSort(nSep1 + 1, nSep2 - 1);
    nSep1 = _FindSeparator(nSep2 - 1, nColumn);
    nSep2 = _FindSeparator(nSep1, nColumn);
  } while (!bEnd && nSep1 >= 0);

  GetParent()->SendMessage(WM_ITEM_SORTED, (WPARAM)m_nSortCol,
                           (LPARAM)m_bSortAscending);
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, LPCTSTR lpText) {
  EndEdit(TRUE);
  _UnsetSortedColumn();
  return CListCtrl::SetItemText(nItem, nSubItem, lpText);
}

int CYReportCtrl::GetColumnCount() const {
  return GetHeaderCtrl()->GetItemCount();
}

int CYReportCtrl::InsertItem(const LVITEM* pItem) {
  EndEdit(TRUE);
  _UnsetSortedColumn();
  const int IDX = CListCtrl::InsertItem(pItem);
  if (IDX >= 0) _AllocItemMemory(IDX);
  return IDX;
}

int CYReportCtrl::InsertItem(int nItem, LPCTSTR lpItem, int nImage) {
  EndEdit(TRUE);
  _UnsetSortedColumn();
  const int IDX = CListCtrl::InsertItem(nItem, lpItem, nImage);
  if (IDX >= 0) _AllocItemMemory(IDX);
  return IDX;
}

int CYReportCtrl::InsertItem(UINT nMask, int nItem, LPCTSTR lpItem, UINT nState,
                             UINT nStateMask, int nImage, LPARAM lParam) {
  EndEdit(TRUE);
  _UnsetSortedColumn();
  const int IDX = CListCtrl::InsertItem(nMask, nItem, lpItem, nState,
                                        nStateMask, nImage, lParam);
  if (IDX >= 0) _AllocItemMemory(IDX);
  return IDX;
}

void CYReportCtrl::SetGridLines(BOOL bSet) {
  DWORD dwStype = GetExtendedStyle();
  if (bSet)
    dwStype |= LVS_EX_GRIDLINES;
  else
    dwStype &= ~LVS_EX_GRIDLINES;

  SetExtendedStyle(dwStype);
}

int CYReportCtrl::InsertColumn(int nCol, const LVCOLUMN* pColumn) {
  EndEdit(TRUE);
  const int IDX = CListCtrl::InsertColumn(nCol, pColumn);
  if (IDX >= 0) _UpdateColumn(IDX, TRUE);
  return IDX;
}

int CYReportCtrl::InsertColumn(int nCol, LPCTSTR lpColumnHeading, int nFormat,
                               int nWidth, int nSubItem) {
  EndEdit(TRUE);
  const int IDX =
      CListCtrl::InsertColumn(nCol, lpColumnHeading, nFormat, nWidth, nSubItem);
  if (IDX >= 0) _UpdateColumn(IDX, TRUE);
  return IDX;
}

BOOL CYReportCtrl::DeleteColumn(int nCol) {
  EndEdit(TRUE);
  const BOOL RES = CListCtrl::DeleteColumn(nCol);
  if (RES) _UpdateColumn(nCol, FALSE);
  return RES;
}

void CYReportCtrl::SetCheckboxeStyle(int nStyle) {
  m_nChkStyle = nStyle;
  EndEdit(TRUE);
  DWORD dwStype = GetExtendedStyle();
  if (nStyle == 0) {
    dwStype &= ~LVS_EX_CHECKBOXES;
  } else {
    dwStype |= LVS_EX_CHECKBOXES;
    _EnsureSingleCheck(-1);
  }

  SetExtendedStyle(dwStype);
}

int CYReportCtrl::MoveTo(int nItem, int nNewPosition) {
  if (!_IsValidIndex(nItem)) return -1;

  EndEdit(TRUE);
  const int ITEMS = CListCtrl::GetItemCount();
  nNewPosition = std::max(0, nNewPosition);
  nNewPosition = std::min(ITEMS - 1, nNewPosition);

  if (nItem == nNewPosition) return nNewPosition;

  _UnsetSortedColumn();

  // Backup all states and attributes
  const int COLS = GetColumnCount();
  const DWORD STATES = GetItemStates(nItem);
  const LPARAM DATA = CListCtrl::GetItemData(nItem);
  CArray<int, int> aImages;
  CStringArray aTexts;
  aImages.SetSize(COLS);
  aTexts.SetSize(COLS);
  for (int i = 0; i < COLS; i++) {
    aImages[i] = GetItemImage(nItem, i);
    aTexts[i] = GetItemText(nItem, i);
  }

  // Delete the item
  CListCtrl::DeleteItem(nItem);

  // Insert a new item to the new position
  const int IDX = CListCtrl::InsertItem(nNewPosition, _T( "" ));

  // Restore all states & attributes to the newly inserted item
  for (int j = 0; j < COLS; j++) {
    CListCtrl::SetItemText(IDX, j, aTexts[j]);
    SetItemImage(IDX, j, aImages[j]);
  }
  CListCtrl::SetItemData(IDX, DATA);
  SetItemStates(IDX, STATES);
  return IDX;
}

int CYReportCtrl::MoveUp(int nItem, int nCount) {
  return MoveTo(nItem, nItem - nCount);
}

BOOL CYReportCtrl::MoveDown(int nItem, int nCount) {
  return MoveTo(nItem, nItem + nCount);
}

void CYReportCtrl::SwapItems(int nItem1, int nItem2) {
  EndEdit(TRUE);
  if (!_IsValidIndex(nItem1) || !_IsValidIndex(nItem2)) return;  // FALSE;

  if (nItem1 == nItem2) return;  // TRUE;

  _UnsetSortedColumn();

  // record previous states first
  const DWORD STATES1 = GetItemStates(nItem1);
  const DWORD STATES2 = GetItemStates(nItem2);
  const LPARAM DATA1 = CListCtrl::GetItemData(nItem1);
  const LPARAM DATA2 = CListCtrl::GetItemData(nItem2);

  // swap item texts and images
  for (int i = 0; i < GetColumnCount(); i++) {
    CString str = GetItemText(nItem1, i);
    CListCtrl::SetItemText(nItem1, i, GetItemText(nItem2, i));
    CListCtrl::SetItemText(nItem2, i, str);
    UINT nImg = GetItemImage(nItem1, i);
    SetItemImage(nItem1, i, GetItemImage(nItem2, i));
    SetItemImage(nItem2, i, nImg);
  }

  // swap item data
  CListCtrl::SetItemData(nItem1, DATA2);
  CListCtrl::SetItemData(nItem2, DATA1);

  // restore states
  SetItemStates(nItem1, STATES2);
  SetItemStates(nItem2, STATES1);

  return;  // TRUE;
}

int CYReportCtrl::MoveToTop(int nItem) { return MoveTo(nItem, -1); }

int CYReportCtrl::MoveToBottom(int nItem) { return MoveTo(nItem, INT_MAX); }

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, TCHAR val) {
  return SetItemText(nItem, nSubItem, CString(val));
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, INT val) {
  return SetItemText(nItem, nSubItem, (LONG)val);
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, UINT val) {
  return SetItemText(nItem, nSubItem, (ULONG)val);
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, DOUBLE val,
                               int nPrecision) {
  CString sText, sFmt;

  if (nPrecision >= 0) {
    sFmt.Format(_T("%%.%df"), nPrecision);
    sText.Format(sFmt, val);
  } else {
    sText.Format(_T("%f"), val);
    sText.TrimRight(_T('0'));
    sText.TrimRight(_T('.'));
  }

  return SetItemText(nItem, nSubItem, sText);
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem,
                               const COleDateTime& dateTime, DWORD dwFlags) {
  return SetItemText(nItem, nSubItem,
                     dateTime.GetStatus() == COleDateTime::valid
                         ? dateTime.Format(dwFlags).GetString()
                         : _T(""));
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, LONG val) {
  CString str;
  str.Format(_T("%d"), val);
  return SetItemText(nItem, nSubItem, str);
}

BOOL CYReportCtrl::SetItemText(int nItem, int nSubItem, ULONG val) {
  CString str;
  str.Format(_T("%u"), val);
  return SetItemText(nItem, nSubItem, str);
}

BOOL CYReportCtrl::DeleteAllColumns() {
  while (GetColumnCount() > 0) DeleteColumn(0);
  return TRUE;
}

LPCTSTR CYReportCtrl::GetSortSeparator() const { return m_pszSeparator; }

void CYReportCtrl::SetSortSeparator(LPCTSTR lpSortSeparator) {
  if (m_pszSeparator != NULL) {
    delete[] m_pszSeparator;
    m_pszSeparator = NULL;
  }

  if (lpSortSeparator != NULL) m_pszSeparator = _tcsdup(lpSortSeparator);
}

int CYReportCtrl::InsertItemEx(int nItem, LPCTSTR lpText, ...) {
  EndEdit(TRUE);
  _UnsetSortedColumn();
  const int IDX = CListCtrl::InsertItem(nItem, lpText);
  if (IDX < 0) return -1;

  va_list list;
  va_start(list, lpText);

  for (int iColumn = 1; iColumn < GetColumnCount(); iColumn++) {
    LPCTSTR lp = va_arg(list, LPCTSTR);
    if (lp != NULL) {
      CListCtrl::SetItemText(IDX, iColumn, lp);
    } else {
      break;
    }
  }

  va_end(list);

  if (IDX >= 0) _AllocItemMemory(IDX);

  return IDX;
}

BOOL CYReportCtrl::_IsEditVisible() const {
  return m_bAllowEdit && m_ptEditting.x >= 0 &&
         m_ptEditting.x < CListCtrl::GetItemCount() && m_ptEditting.y >= 0 &&
         m_ptEditting.y < GetColumnCount();
}

void CYReportCtrl::SetEditable(BOOL bSet) {
  if (!bSet) EndEdit(TRUE);
  m_bAllowEdit = bSet;
}

BOOL CYReportCtrl::IsEditable() const { return m_bAllowEdit; }

BOOL CYReportCtrl::_ItemCheckMonitor(int nIndex, BOOL bBefore, BOOL bAfter,
                                     UINT nMsg) {
  if (!_IsValidIndex(nIndex) || m_nChkStyle == RC_CHKBOX_NONE ||
      (bBefore && bAfter) || (!bBefore && !bAfter)) {
    return FALSE;
  }

  if (m_nChkStyle == RC_CHKBOX_SINGLE) {
    // Only one item can be checked
    if (!bBefore && bAfter) {
      SetAllItemStates(RC_ITEM_CHECKED, RC_ITEM_UNCHECKED);  // uncheck all
      SetItemStates(nIndex, RC_ITEM_CHECKED);
    }
  } else if (m_nChkStyle == RC_CHKBOX_DISABLED) {
    // Cannot change the item checked/unchecked states by mouse clicks
    SetItemStates(nIndex, bBefore ? RC_ITEM_CHECKED : RC_ITEM_UNCHECKED);
    return TRUE;
  }

  SetAllItemStates(RC_ITEM_SELECTED, RC_ITEM_UNSELECTED);  // unselect all
  SetItemStates(nIndex, RC_ITEM_SELECTED | RC_ITEM_FOCUSED);
  GetParent()->SendMessage(WM_ON_CHKBOX, (WPARAM)nIndex, (LPARAM)nMsg);
  return TRUE;
}

int CYReportCtrl::GetCheckboxStyle() const { return m_nChkStyle; }

void CYReportCtrl::_StringSplit(const CString& str, CStringArray& arr,
                                TCHAR chDelimitior) {
  int nStart = 0, nEnd = 0;
  arr.RemoveAll();

  while (nEnd < str.GetLength()) {
    // determine the paragraph ("xxx,xxx,xxx;")
    nEnd = str.Find(chDelimitior, nStart);
    if (nEnd == -1) {
      // reached the end of string
      nEnd = str.GetLength();
    }

    CString s = str.Mid(nStart, nEnd - nStart);
    if (!s.IsEmpty()) arr.Add(s);

    nStart = nEnd + 1;
  }
}

BOOL CYReportCtrl::SetSortable(BOOL bSet) {
  if (!HasColumnHeader()) return FALSE;

  LONG lStyle = ::GetWindowLong(GetHeaderCtrl()->GetSafeHwnd(), GWL_STYLE);
  if (bSet) {
    lStyle |= HDS_BUTTONS;
  } else {
    lStyle &= ~HDS_BUTTONS;
    _UnsetSortedColumn();
  }
  ::SetWindowLong(GetHeaderCtrl()->GetSafeHwnd(), GWL_STYLE, lStyle);
  CListCtrl::GetHeaderCtrl()->RedrawWindow();
  return TRUE;
}

DWORD CYReportCtrl::SetExtendedStyle(DWORD dwNewStyle) {
  dwNewStyle &= ~MUST_NOT_EX_STYLE;
  dwNewStyle |= MUST_EX_STYLE;
  return CListCtrl::SetExtendedStyle(dwNewStyle);
}

BOOL CYReportCtrl::PreCreateWindow(CREATESTRUCT& cs) {
  // TODO: Add your specialized code here and/or call the base class
  cs.style &= ~MUST_NOT_STYLE;
  cs.style |= MUST_STYLE;
  return CListCtrl::PreCreateWindow(cs);
}

BOOL CYReportCtrl::PreTranslateMessage(MSG* pMsg) {
  // TODO: Add your specialized code here and/or call the base class
  if (pMsg->message == WM_KEYDOWN) {
    if (!_IsEditVisible()) {
      // disable user from check/uncheck the checkboxes using space key
      // things get nasty if the user is HOLDING the space bar down
      if (pMsg->wParam == VK_SPACE) return TRUE;
    } else {
      POINT pt = m_ptEditting;
      switch (pMsg->wParam) {
        case VK_ESCAPE:  // Cancel edit
          EndEdit(FALSE);
          return TRUE;

        case VK_RETURN:  // Commit edit
          EndEdit(TRUE);
          return TRUE;

        case VK_TAB:  // switch edit sub items
          if (pt.y == GetColumnCount() - 1)
            pt.y = 0;
          else
            pt.y++;
          EndEdit(TRUE);
          StartEdit(pt.x, pt.y);
          return TRUE;

        case VK_UP:  // edit upper item
          if (pt.x > 0) {
            pt.x--;
            EndEdit(TRUE);
            StartEdit(pt.x, pt.y);
            EnsureVisible(pt.x, FALSE);
            return TRUE;
          }
          break;

        case VK_DOWN:  // edit lower item
          if (pt.x < CListCtrl::GetItemCount() - 1) {
            pt.x++;
            EndEdit(TRUE);
            StartEdit(pt.x, pt.y);
            EnsureVisible(pt.x, FALSE);
            return TRUE;
          }
          break;

        default:
          break;
      }
    }
  }

  return CListCtrl::PreTranslateMessage(pMsg);
}

CEdit* CYReportCtrl::GetEditControl() { return m_pWndEdit; }

BOOL CYReportCtrl::Create(CWnd* pParentWnd, UINT nID, LPCRECT lpRect,
                          DWORD dwStyle) {
  // TODO: Add your specialized code here and/or call the base class
  ASSERT(pParentWnd != NULL);

  dwStyle &= ~MUST_NOT_STYLE;
  dwStyle |= MUST_STYLE;

  CRect rect;
  if (lpRect == NULL)
    pParentWnd->GetClientRect(&rect);
  else
    rect = *lpRect;

  return CListCtrl::Create(dwStyle, rect, pParentWnd, nID);
}

void CYReportCtrl::PreSubclassWindow() {
  // TODO: Add your specialized code here and/or call the base class
  LONG lStyle = ::GetWindowLong(GetSafeHwnd(), GWL_STYLE);
  lStyle &= ~MUST_NOT_STYLE;
  lStyle |= MUST_STYLE;
  ::SetWindowLong(GetSafeHwnd(), GWL_STYLE, lStyle);
  SetExtendedStyle(0);
  //	ASSERT(GetHeaderCtrl() != NULL);
  CListCtrl::PreSubclassWindow();
}

BOOL CYReportCtrl::IsSortable() const {
  if (!HasColumnHeader()) return FALSE;

  LONG lStyle = ::GetWindowLong(GetHeaderCtrl()->GetSafeHwnd(), GWL_STYLE);
  return (lStyle & HDS_BUTTONS) != 0;
}

BOOL CYReportCtrl::HasColumnHeader() const {
  return (GetStyle() & LVS_NOCOLUMNHEADER) == 0;
}

void CYReportCtrl::ResizeToFitParent() {
  // resize the list ctrl to fit parent client area
  if (GetSafeHwnd() != NULL) {
    CRect rect;
    GetParent()->GetClientRect(&rect);
    MoveWindow(&rect);
  }
}

BOOL CYReportCtrl::ModifyStyleEx(DWORD dwRemove, DWORD dwAdd, UINT nFlags) {
  dwRemove &= ~MUST_EX_STYLE;
  dwRemove |= MUST_NOT_EX_STYLE;
  dwAdd &= ~MUST_NOT_EX_STYLE;
  dwAdd |= MUST_EX_STYLE;
  return CListCtrl::ModifyStyleEx(dwRemove, dwAdd, nFlags);
}

BOOL CYReportCtrl::ModifyStyle(DWORD dwRemove, DWORD dwAdd, UINT nFlags) {
  dwRemove &= ~MUST_STYLE;
  dwRemove |= MUST_NOT_STYLE;
  dwAdd &= ~MUST_NOT_STYLE;
  dwAdd |= MUST_STYLE;
  return CListCtrl::ModifyStyle(dwRemove, dwAdd, nFlags);
}

void CYReportCtrl::_MouseClkMonitor(UINT nMsg, UINT nFlags, CPoint point,
                                    BOOL bTriggerEdit) {
  LVHITTESTINFO hti;
  hti.pt = point;
  const int IDX = SubItemHitTest(&hti);
  const BOOL BEFORE = CListCtrl::GetCheck(IDX) > 0;
  const BOOL WAS_EDIT = _IsEditVisible();
  EndEdit(TRUE);
  const BOOL WASACTIVE =
      bTriggerEdit ? ExamItemStates(IDX, RC_ITEM_FOCUSED | RC_ITEM_SELECTED)
                   : FALSE;

  switch (nMsg) {
    case WM_LBUTTONDOWN:
      CListCtrl::OnLButtonDown(nFlags, point);
      break;

    case WM_LBUTTONDBLCLK:
      CListCtrl::OnLButtonDblClk(nFlags, point);
      break;

    case WM_MBUTTONDOWN:
      CListCtrl::OnMButtonDown(nFlags, point);
      break;

    case WM_MBUTTONDBLCLK:
      CListCtrl::OnMButtonDblClk(nFlags, point);
      break;

    case WM_RBUTTONDOWN:
      CListCtrl::OnRButtonDown(nFlags, point);
      break;

    case WM_RBUTTONDBLCLK:
      CListCtrl::OnRButtonDblClk(nFlags, point);
      break;

    default:
      break;
  }

  const BOOL STATSCHANGED =
      _ItemCheckMonitor(IDX, BEFORE, CListCtrl::GetCheck(IDX) > 0, nMsg);

  if (bTriggerEdit && m_bAllowEdit && !STATSCHANGED && !WAS_EDIT && WASACTIVE)
    StartEdit(IDX, hti.iSubItem);
}

BOOL CYReportCtrl::SetItemImage(int nItem, int nSubItem, int nImageIndex) {
  return CListCtrl::SetItem(nItem, nSubItem, LVIF_IMAGE, NULL, nImageIndex, 0,
                            0, 0);
}

int CYReportCtrl::GetItemImage(int nItem, int nSubItem) const {
  LVITEM lvi;
  lvi.iItem = nItem;
  lvi.iSubItem = nSubItem;
  lvi.mask = LVIF_IMAGE;
  return CListCtrl::GetItem(&lvi) ? lvi.iImage : -1;
}

CImageList* CYReportCtrl::SetImageList(CImageList* pImageList) {
  return CListCtrl::SetImageList(pImageList, LVSIL_SMALL);
}

CImageList* CYReportCtrl::GetImageList() const {
  return CListCtrl::GetImageList(LVSIL_SMALL);
}

CImageList* CYReportCtrl::SetImageList(UINT nBitmapID, COLORREF crMask) {
  m_imgList.DeleteImageList();
  m_imgList.Create(nBitmapID, 16, 4, crMask);
  return CListCtrl::SetImageList(&m_imgList, LVSIL_SMALL);
}

BOOL CYReportCtrl::StartEdit(int nItem, int nSubItem) {
  // Get the grid width and height
  if (!m_bAllowEdit || !_IsValidIndex(nItem) || nSubItem < 0 ||
      nSubItem >= GetColumnCount())
    return FALSE;

  if (m_ptEditting.x == nItem && m_ptEditting.y == nSubItem) return TRUE;

  EndEdit(TRUE);
  m_ptEditting.x = nItem;
  m_ptEditting.y = nSubItem;
  SetAllItemStates(RC_ITEM_SELECTED, RC_ITEM_UNSELECTED);  // unselect all
  SetItemStates(m_ptEditting.x, RC_ITEM_SELECTED | RC_ITEM_FOCUSED);

  // determine editbox font and alignment
  const DWORD FMT = _GetHeaderTextFormat(nSubItem);
  if (FMT != m_dwPrevEditFmt) {
    m_dwPrevEditFmt = FMT;

    // Funny thing:
    // Changing CEdit style among ES_LEFT, ES_CENTER, ES_RIGHT at runtime works
    // sometimes and fails other times. It just cannot guarantee to be succeed.
    // So I decided to destroy and recreate the CEdit every time when the text
    // format changes.
    if (m_pWndEdit->GetSafeHwnd() != NULL) m_pWndEdit->DestroyWindow();

    if (!m_pWndEdit->Create(
            ES_AUTOHSCROLL | ES_NOHIDESEL | WS_CHILD | WS_BORDER | FMT,
            CRect(0, 0, 1, 1), this, 0))
      return FALSE;
  } else {
    if (m_pWndEdit->GetSafeHwnd() == NULL &&
        !m_pWndEdit->Create(
            ES_AUTOHSCROLL | ES_NOHIDESEL | WS_CHILD | WS_BORDER | FMT,
            CRect(0, 0, 1, 1), this, 0)) {
      return FALSE;
    }
  }

  m_pWndEdit->SetFont(GetFont());

  CRect rcEdit;
  ListView_GetSubItemRect(GetSafeHwnd(), m_ptEditting.x, m_ptEditting.y,
                          LVIR_LABEL, &rcEdit);
  if (m_ptEditting.y > 0 && GetImageList() != NULL &&
      GetItemImage(m_ptEditting.x, m_ptEditting.y) >= 0)
    rcEdit.DeflateRect(16, 0, 0, 0);

  // Move the editbox to that grid, obtain text from the grid, display the
  // editbox, and, finally, highlights all text in the editbox and set the
  // windows focus to the editbox.
  m_pWndEdit->MoveWindow(&rcEdit);
  m_pWndEdit->SetWindowText(GetItemText(m_ptEditting.x, m_ptEditting.y));
  m_pWndEdit->ShowWindow(SW_SHOW);
  m_pWndEdit->SetSel(0, -1);
  m_pWndEdit->SetFocus();
  return TRUE;
}

BOOL CYReportCtrl::EndEdit(BOOL bCommit) {
  if (!_IsEditVisible()) return FALSE;

  CString str;
  m_pWndEdit->GetWindowText(str);
  BOOL bChanged =
      bCommit && str.Compare(GetItemText(m_ptEditting.x, m_ptEditting.y)) != 0;
  if (bChanged) {
    // update the list item
    CListCtrl::SetItemText(m_ptEditting.x, m_ptEditting.y, str);
    _UnsetSortedColumn();
    GetParent()->SendMessage(WM_EDIT_COMMITTED, (WPARAM)m_ptEditting.x,
                             (LPARAM)m_ptEditting.y);
  }
  m_pWndEdit->ShowWindow(SW_HIDE);
  m_ptEditting.x = -1;
  m_ptEditting.y = -1;
  return bChanged;
}

BOOL CYReportCtrl::SetHeaderImage(int nColumn, int nImageIndex,
                                  BOOL bLeftSide) {
  if (GetHeaderCtrl()->GetImageList() == NULL)
    CListCtrl::GetHeaderCtrl()->SetImageList(GetImageList());

  HDITEM hi;
  ::memset(&hi, 0, sizeof(HDITEM));
  hi.mask = HDI_FORMAT;
  if (!GetHeaderCtrl()->GetItem(nColumn, &hi)) return FALSE;

  hi.mask |= HDI_IMAGE;
  hi.fmt |= HDF_IMAGE;

  if (!bLeftSide)
    hi.fmt |= HDF_BITMAP_ON_RIGHT;  // draw the image on right side of text

  hi.iImage = nImageIndex;
  return CListCtrl::GetHeaderCtrl()->SetItem(nColumn, &hi);
}

int CYReportCtrl::GetSortedColumn() const { return m_nSortCol; }

BOOL CYReportCtrl::IsSortAscending() const { return m_bSortAscending; }

void CYReportCtrl::_UnsetSortedColumn() {
  m_nSortCol = -1;
  m_bSortAscending = TRUE;
}

DWORD CYReportCtrl::_GetHeaderTextFormat(int nColumn) const {
  if (!HasColumnHeader()) return ES_LEFT;

  HDITEM hd;
  hd.mask = HDI_FORMAT;
  if (!GetHeaderCtrl()->GetItem(nColumn, &hd)) return ES_LEFT;

  if (hd.fmt & HDF_CENTER) {
    return ES_CENTER;
  } else if (hd.fmt & HDF_RIGHT) {
    return ES_RIGHT;
  } else {
    return ES_LEFT;
  }
}

int CYReportCtrl::GetHeaderImage(int nColumn) const {
  HDITEM hi;
  ::memset(&hi, 0, sizeof(HDITEM));
  hi.mask = HDI_IMAGE;
  return !GetHeaderCtrl()->GetItem(nColumn, &hi) ? hi.iImage : -1;
}

CImageList* CYReportCtrl::SetHeaderImageList(CImageList* pImageList) {
  return CListCtrl::GetHeaderCtrl()->SetImageList(pImageList);
}

CImageList* CYReportCtrl::SetHeaderImageList(UINT nBitmapID, COLORREF crMask) {
  m_headerImgList.Create(nBitmapID, 16, 4, crMask);
  return SetHeaderImageList(&m_headerImgList);
}

BOOL CYReportCtrl::ExamItemStates(int nItem, DWORD dwStates) const {
  if (dwStates == RC_ITEM_NONE) return FALSE;

  if (dwStates & RC_ITEM_ALL) return TRUE;

  return (GetItemStates(nItem) & dwStates) == dwStates;
}

int CYReportCtrl::GetItemCount(DWORD dwStates) const {
  const int ITEMS = CListCtrl::GetItemCount();
  if (dwStates == RC_ITEM_ALL) return ITEMS;

  int nCount = 0;
  for (int i = 0; i < ITEMS; i++) {
    if (ExamItemStates(i, dwStates)) nCount++;
  }
  return nCount;
}

int CYReportCtrl::GetFirstItem(DWORD dwStates, int nStartAfter) const {
  const int ITEMS = CListCtrl::GetItemCount();
  nStartAfter = std::max(-1, nStartAfter);
  for (int i = nStartAfter + 1; i < ITEMS; i++) {
    if (ExamItemStates(i, dwStates)) return i;
  }
  return -1;
}

int CYReportCtrl::GetLastItem(DWORD dwStates, int nStartBefore) const {
  const int ITEMS = CListCtrl::GetItemCount();
  nStartBefore = nStartBefore < 0 ? ITEMS - 1 : std::min(ITEMS, nStartBefore);
  for (int i = nStartBefore - 1; i >= 0; i--) {
    if (ExamItemStates(i, dwStates)) return i;
  }
  return -1;
}

void CYReportCtrl::InvertItems(int nType) {
  const int ITEMS = CListCtrl::GetItemCount();
  if (nType == RC_INVERT_SELECTION) {
    for (int i = 0; i < ITEMS; i++)
      SetItemStates(i, ExamItemStates(i, RC_ITEM_SELECTED) ? RC_ITEM_UNSELECTED
                                                           : RC_ITEM_SELECTED);
  } else if (nType == RC_INVERT_CHECKMARK) {
    for (int i = 0; i < ITEMS; i++)
      SetItemStates(i, ExamItemStates(i, RC_ITEM_CHECKED) ? RC_ITEM_UNCHECKED
                                                          : RC_ITEM_CHECKED);
  }
}

DWORD CYReportCtrl::GetItemStates(int nItem) const {
  DWORD dwStates = 0;

  if (CListCtrl::GetItemState(nItem, LVIS_SELECTED))
    dwStates |= RC_ITEM_SELECTED;
  else
    dwStates |= RC_ITEM_UNSELECTED;

  if (CListCtrl::GetCheck(nItem) > 0)
    dwStates |= RC_ITEM_CHECKED;
  else
    dwStates |= RC_ITEM_UNCHECKED;

  if (CListCtrl::GetItemState(nItem, LVIS_FOCUSED))
    dwStates |= RC_ITEM_FOCUSED;
  else
    dwStates |= RC_ITEM_UNFOCUSED;

  return dwStates;
}

BOOL CYReportCtrl::SetItemStates(int nItem, DWORD dwNewStates) {
  BOOL bResult = _SetItemStatesNoVerify(nItem, dwNewStates);
  if (dwNewStates & RC_ITEM_CHECKED) _EnsureSingleCheck(nItem);
  return bResult;
}

int CYReportCtrl::SetAllItemStates(DWORD dwOldStates, DWORD dwNewStates) {
  if (dwNewStates == RC_ITEM_NONE || dwOldStates == RC_ITEM_NONE) return 0;

  int nCount = 0;
  const int ITEMS = CListCtrl::GetItemCount();
  for (int i = 0; i < ITEMS; i++) {
    if (dwOldStates == RC_ITEM_ALL || ExamItemStates(i, dwOldStates)) {
      SetItemStates(i, dwNewStates);
      nCount++;
    }
  }

  if (dwNewStates & RC_ITEM_CHECKED) _EnsureSingleCheck(-1);

  return nCount;
}

void CYReportCtrl::_EnsureSingleCheck(int nItem) {
  if (m_nChkStyle == RC_CHKBOX_SINGLE) {
    const int FIRST = nItem < 0 ? GetFirstItem(RC_ITEM_CHECKED) : nItem;
    if (FIRST >= 0) {
      const int ITEMS = CListCtrl::GetItemCount();
      for (int i = FIRST + 1; i < ITEMS; i++) {
        if (CListCtrl::GetCheck(i)) CListCtrl::SetCheck(i, FALSE);
      }
    }
  }
}

BOOL CYReportCtrl::_SetItemStatesNoVerify(int nItem, DWORD dwNewStates) {
  if (dwNewStates == RC_ITEM_NONE) return FALSE;

  BOOL bResult = TRUE;

  if (dwNewStates & RC_ITEM_SELECTED)
    bResult &= CListCtrl::SetItemState(nItem, LVIS_SELECTED, LVIS_SELECTED);

  if (dwNewStates & RC_ITEM_UNSELECTED)
    bResult &= CListCtrl::SetItemState(nItem, 0, LVIS_SELECTED);

  if (dwNewStates & RC_ITEM_CHECKED)
    bResult &= CListCtrl::SetCheck(nItem, TRUE);

  if (dwNewStates & RC_ITEM_UNCHECKED)
    bResult &= CListCtrl::SetCheck(nItem, FALSE);

  if (dwNewStates & RC_ITEM_FOCUSED)
    bResult &= CListCtrl::SetItemState(nItem, LVIS_FOCUSED, LVIS_FOCUSED);

  if (dwNewStates & RC_ITEM_UNFOCUSED)
    bResult &= CListCtrl::SetItemState(nItem, 0, LVIS_FOCUSED);

  return bResult;
}

BOOL CYReportCtrl::SetCheck(int nItem, BOOL bCheck) {
  const BOOL RES = CListCtrl::SetCheck(nItem, bCheck);
  if (RES && bCheck) _EnsureSingleCheck(nItem);
  return RES;
}

CString CYReportCtrl::GetHeaderText(int nColumn) const {
  if (!HasColumnHeader()) return _T("");

  HDITEM hd;
  TCHAR szBuffer[256] = _T("");
  hd.mask = HDI_TEXT;
  hd.pszText = szBuffer;
  hd.cchTextMax = 255;
  return GetHeaderCtrl()->GetItem(nColumn, &hd) ? hd.pszText : _T("");
}

#pragma warning(push)
#pragma warning( disable : 4267 )

BOOL CYReportCtrl::SetHeaderText(int nColumn, LPCTSTR lpText) {
  if (!HasColumnHeader()) return FALSE;

  LPTSTR psz = NULL;
  if (lpText == NULL) {
    psz = new TCHAR[1];
    *psz = _T('\0');
  } else {
    psz = _tcsdup(lpText);
  }
  HDITEM hd;
  hd.mask = HDI_TEXT;
  hd.pszText = psz;
  hd.cchTextMax = _tcslen(psz);
  const BOOL RES = CListCtrl::GetHeaderCtrl()->SetItem(nColumn, &hd);
  delete[] psz;
  return RES;
}

#pragma warning(pop)

const CHeaderCtrl* CYReportCtrl::GetHeaderCtrl() const {
  // Yes, CListCtrl already provides "GetHeaderCtrl", but not const.
  // I desperately need a "const" version of "GetHeaderCtrl" because that's the
  // only way to make "GetColumnCount" const, which, in turn, is being called by
  // A LOT of const member functions. So if "GetHeaderCtrl" is not const, there
  // will be almost no const member function at all in this class. Terrible.
  return (
      const CHeaderCtrl*)(CWnd::FromHandle(ListView_GetHeader(GetSafeHwnd())));
}

void CYReportCtrl::_FreeItemMemory(int nItem) {
  CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
  if (p != NULL) {
    CListCtrl::SetItemData(nItem, 0);
    delete p;
  }
}

void CYReportCtrl::_AllocItemMemory(int nItem) {
  ASSERT(_IsValidIndex(nItem));
  const int COLS = GetColumnCount();
  ASSERT(COLS > 0);
  CItemData* pData = new CItemData;
  pData->dwData = CListCtrl::GetItemData(nItem);
  pData->aTextColors.SetSize(COLS);
  pData->aBkColors.SetSize(COLS);
  for (int i = 0; i < COLS; i++) {
    pData->aTextColors[i] = ::GetSysColor(COLOR_WINDOWTEXT);
    pData->aBkColors[i] = ::GetSysColor(COLOR_WINDOW);
  }
  CListCtrl::SetItemData(nItem, reinterpret_cast<LPARAM>(pData));
}

void CYReportCtrl::_UpdateColumn(int nColumn, BOOL bInsert) {
  const int ITEMS = GetItemCount();
  for (int i = 0; i < ITEMS; i++) {
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(i));
    ASSERT(p != NULL);
    if (bInsert)
      p->InsertColumn(nColumn);
    else
      p->DeleteColumn(nColumn);
  }
}

BOOL CYReportCtrl::SetItemData(int nItem, LPARAM dwData) {
  CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
  if (p == NULL) return FALSE;
  p->dwData = dwData;
  return CListCtrl::SetItemData(nItem, reinterpret_cast<LPARAM>(p));
}

LPARAM CYReportCtrl::GetItemData(int nItem) const {
  CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
  return p == NULL ? 0 : p->dwData;
}

BOOL CYReportCtrl::GetItem(LVITEM* pItem) const {
  const BOOL RES = CListCtrl::GetItem(pItem);
  if (RES && (pItem->mask & LVIF_PARAM) != 0) {
    CItemData* p = (CItemData*)(pItem->lParam);
    if (p != NULL) pItem->lParam = p->dwData;
  }
  return RES;
}

BOOL CYReportCtrl::SetItem(const LVITEM* pItem) {
  if (pItem == NULL) return FALSE;

  LVITEM li;
  memcpy(&li, pItem, sizeof(LVITEM));
  if ((li.mask & LVIF_PARAM) != 0) {
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(li.iItem));
    if (p != NULL) {
      p->dwData = li.lParam;
      li.lParam = (LPARAM)p;
    }
  }
  return CListCtrl::SetItem(&li);
}

BOOL CYReportCtrl::SetItem(int nItem, int nSubItem, UINT nMask,
                           LPCTSTR lpszItem, int nImage, UINT nState,
                           UINT nStateMask, LPARAM lParam) {
  if ((nMask & LVIF_PARAM) != 0) {
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
    if (p != NULL) {
      p->dwData = lParam;
      lParam = (LPARAM)p;
    }
  }
  return CListCtrl::SetItem(nItem, nSubItem, nMask, lpszItem, nImage, nState,
                            nStateMask, lParam);
}

void CYReportCtrl::SetItemTextColor(int nItem, int nSubItem, COLORREF color,
                                    BOOL bRedraw) {
  if (color == COLOR_INVALID) color = ::GetSysColor(COLOR_WINDOWTEXT);
  const int ROWS = GetItemCount();
  const int COLS = GetColumnCount();
  BOOL bRowValid = nItem >= 0 && nItem < ROWS;
  BOOL bColValid = nSubItem >= 0 && nSubItem < COLS;

  if (bRowValid && bColValid) {
    // apply to individual grid
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
    ASSERT(p != NULL);
    p->aTextColors[nSubItem] = color;
  } else if (bRowValid && !bColValid) {
    // apply to whole row for the existing item
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
    ASSERT(p != NULL);
    for (int i = 0; i < COLS; i++) p->aTextColors[i] = color;
  } else if (!bRowValid && bColValid) {
    // apply to whole column for all existing items
    for (int i = 0; i < ROWS; i++) {
      CItemData* p = (CItemData*)(CListCtrl::GetItemData(i));
      ASSERT(p != NULL);
      p->aTextColors[nSubItem] = color;
    }
  } else {
    // apply to whole table for all existing items
    for (int i = 0; i < ROWS; i++) {
      CItemData* p = (CItemData*)(CListCtrl::GetItemData(i));
      ASSERT(p != NULL);
      for (int j = 0; j < COLS; j++) p->aTextColors[j] = color;
    }
  }

  if (bRedraw) RedrawWindow();
}

void CYReportCtrl::SetItemBkColor(int nItem, int nSubItem, COLORREF color,
                                  BOOL bRedraw) {
  if (color == COLOR_INVALID) color = ::GetSysColor(COLOR_WINDOW);
  const int ROWS = GetItemCount();
  const int COLS = GetColumnCount();
  BOOL bRowValid = nItem >= 0 && nItem < ROWS;
  BOOL bColValid = nSubItem >= 0 && nSubItem < COLS;

  if (bRowValid && bColValid) {
    // apply to individual grid
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
    ASSERT(p != NULL);
    p->aBkColors[nSubItem] = color;
  } else if (bRowValid && !bColValid) {
    // apply to whole row for the existing item
    CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
    ASSERT(p != NULL);
    for (int i = 0; i < COLS; i++) p->aBkColors[i] = color;
  } else if (!bRowValid && bColValid) {
    // apply to whole column for all existing items
    for (int i = 0; i < ROWS; i++) {
      CItemData* p = (CItemData*)(CListCtrl::GetItemData(i));
      ASSERT(p != NULL);
      p->aBkColors[nSubItem] = color;
    }
  } else {
    // apply to whole table for all existing items
    for (int i = 0; i < ROWS; i++) {
      CItemData* p = (CItemData*)(CListCtrl::GetItemData(i));
      ASSERT(p != NULL);
      for (int j = 0; j < COLS; j++) p->aBkColors[j] = color;
    }
  }

  if (bRedraw) RedrawWindow();
}

COLORREF CYReportCtrl::GetItemTextColor(int nItem, int nSubItem) const {
  if (!_IsValidIndex(nItem) || nSubItem < 0 || nSubItem >= GetColumnCount())
    return COLOR_INVALID;
  CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
  ASSERT(p != NULL);
  return p->aTextColors[nSubItem];
}

COLORREF CYReportCtrl::GetItemBkColor(int nItem, int nSubItem) const {
  if (!_IsValidIndex(nItem) || nSubItem < 0 || nSubItem >= GetColumnCount())
    return COLOR_INVALID;
  CItemData* p = (CItemData*)(CListCtrl::GetItemData(nItem));
  ASSERT(p != NULL);
  return p->aBkColors[nSubItem];
}

BOOL CYReportCtrl::_PartialSort(int nStart, int nEnd) {
  if (nStart >= nEnd || !_IsValidIndex(nStart) || !_IsValidIndex(nEnd))
    return FALSE;

  const int COUNT = nEnd - nStart + 1;
  int i = 0;
  int* aIndices = new int[COUNT];
  for (i = 0; i < COUNT; i++) aIndices[i] = nStart + i;

  _QuickSortRecursive(aIndices, 0, COUNT - 1);

  // rearrange items
  const int COLS = GetColumnCount();
  ROWINFO* aRows = new ROWINFO[COUNT];
  for (i = 0; i < COUNT; i++) {
    int n = aIndices[i];
    aRows[i].dwStates = GetItemStates(aIndices[i]);
    aRows[i].dwData = CListCtrl::GetItemData(aIndices[i]);
    aRows[i].aImages.SetSize(COLS);
    aRows[i].aTexts.SetSize(COLS);
    for (int j = 0; j < COLS; j++) {
      aRows[i].aImages[j] = GetItemImage(aIndices[i], j);
      aRows[i].aTexts[j] = GetItemText(aIndices[i], j);
    }
  }

  for (i = 0; i < COUNT; i++) {
    SetItemStates(nStart + i, aRows[i].dwStates);
    CListCtrl::SetItemData(nStart + i, aRows[i].dwData);
    for (int j = 0; j < COLS; j++) {
      SetItemImage(nStart + i, j, aRows[i].aImages[j]);
      CListCtrl::SetItemText(nStart + i, j, aRows[i].aTexts[j]);
    }
  }
  delete[] aRows;
  delete[] aIndices;
  return TRUE;
}

int CYReportCtrl::_CompareItems(int nItem1, int nItem2) {
  const CString s1 = GetItemText(nItem1, m_nSortCol);
  const CString s2 = GetItemText(nItem2, m_nSortCol);

  DWORD dw1, dw2;
  if (_ITEM_COMPARE_FUNCS::_IsHexNumber(s1, dw1) &&
      _ITEM_COMPARE_FUNCS::_IsHexNumber(s2, dw2))
    return _ITEM_COMPARE_FUNCS::_HexNumberCompare(dw1, dw2);

  double f1, f2;
  if (_ITEM_COMPARE_FUNCS::_IsDecNumber(s1, f1) &&
      _ITEM_COMPARE_FUNCS::_IsDecNumber(s2, f2))
    return _ITEM_COMPARE_FUNCS::_DecNumberCompare(f1, f2);

  COleDateTime date1, date2;
  if (_ITEM_COMPARE_FUNCS::_IsDate(s1, date1) &&
      _ITEM_COMPARE_FUNCS::_IsDate(s2, date2))
    return _ITEM_COMPARE_FUNCS::_DateCompare(date1, date2);

  // plain text.
  return s1.Compare(s2);
}

int CYReportCtrl::_FindSeparator(int nStartAfter, int nColumn) const {
  if (m_pszSeparator == NULL) return -1;

  const int ITEMS = GetItemCount();
  for (int i = nStartAfter + 1; i < ITEMS; i++) {
    if (GetItemText(i, nColumn) == m_pszSeparator) return i;
  }
  return -1;
}

void CYReportCtrl::_QuickSortRecursive(int* pArr, int nLow, int nHigh) {
  int i = nHigh, j = nLow;
  int n = pArr[(nLow + nHigh) / 2];
  do {
    if (m_bSortAscending) {
      while (_CompareItems(pArr[j], n) < 0) j++;

      while (_CompareItems(pArr[i], n) > 0) i--;
    } else {
      while (_CompareItems(pArr[j], n) > 0) j++;

      while (_CompareItems(pArr[i], n) < 0) i--;
    }

    if (i >= j) {
      if (i != j) {
        int nTemp = pArr[i];
        pArr[i] = pArr[j];
        pArr[j] = nTemp;
      }

      i--;
      j++;
    }

  } while (j <= i);

  if (nLow < i) _QuickSortRecursive(pArr, nLow, i);

  if (j < nHigh) _QuickSortRecursive(pArr, j, nHigh);
}

int CYReportCtrl::FindItem(LVFINDINFO* pFindInfo, int nStart) const {
  if (pFindInfo->flags & LVFI_PARAM) {
    for (int n = 0; n < GetItemCount(); n++) {
      CItemData* p = (CItemData*)(CListCtrl::GetItemData(n));
      if (p->dwData == pFindInfo->lParam) return n;
    }
    return -1;
  } else
    return CListCtrl::FindItem(pFindInfo, nStart);
}
