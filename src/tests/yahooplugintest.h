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

// The Yahoo plugin, for the tests that need a data source

#pragma once

// headers that yahoodata.h expects to be already included
#include <afxwin.h>
#include <afxdisp.h>
#include <boost/algorithm/string.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <misc.h>
#include <strings.h>
#include <datetime.h>
#include <filesymbols.h>
#include <log.h>
#include <hinstance.h>
#include <yloader.h>
#include <exceptions.h>
#include <ypluginhelper.h>
#include <tokenizer.h>
#include <miscwin.h>

#include <yahoodata.h>

#ifdef _DEBUG
constexpr const wchar_t* YAHOO_PLUGIN_FILE = L"yahood.ypi";
#else
constexpr const wchar_t* YAHOO_PLUGIN_FILE = L"yahooplugin.ypi";
#endif

// the plugin is built in the same folder as the tests dll
inline YDataSourcePluginPtr yahooPlugin() {
  static const YDataSourcePluginPtr plugin = [] {
    HMODULE module = 0;
    GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      reinterpret_cast<LPCTSTR>(&yahooPlugin), &module);
    wchar_t path[MAX_PATH] = {};
    GetModuleFileName(module, path, MAX_PATH);
    const std::wstring dll(path);
    return std::make_shared<YDataSourcePlugin>(dll.substr(0, dll.find_last_of(L'\\') + 1) + YAHOO_PLUGIN_FILE);
  }();
  return plugin;
}
