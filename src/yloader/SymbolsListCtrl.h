/*
Copyright (C) 2020  YLoader.com

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include <sharedptr.h>
#include "reportctrl.h"

// The symbols of the current symbols file, in a one-column report list
// drawn like the event list
class CSymbolsList : public ::CYReportCtrl {
 public:
  void init() {
    SetExtendedStyle(GetExtendedStyle() | LVS_EX_DOUBLEBUFFER);

    InsertColumn(0, L"Symbol", LVCFMT_LEFT, ::MulDiv(60, ::GetDpiForWindow(m_hWnd), 96));

    // The column always takes the full width of the list
    EnableFitLastColumn();

    MeasureRowHeight();
  }

  // Shows the symbols sorted case-insensitively, as the old list box did
  void setSymbols(const StrList& symbols) {
    std::vector<std::wstring> sorted(symbols.begin(), symbols.end());
    std::sort(sorted.begin(), sorted.end(), [](const std::wstring& a, const std::wstring& b) {
      return ::lstrcmpi(a.c_str(), b.c_str()) < 0;
    });

    SetRedraw(FALSE);
    DeleteAllItems();
    int i = 0;
    for (const auto& symbol : sorted) InsertItem(i++, symbol.c_str());
    SetRedraw(TRUE);
    Invalidate();
  }

  void clear() { DeleteAllItems(); }
};
