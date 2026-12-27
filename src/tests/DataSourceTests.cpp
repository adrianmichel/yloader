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

// Tests for the versions of YLoader: how they are written, their order, and the
// Tests for the data source that YLoader uses when none, or one, was chosen

#include "pch.h"

#include "yahooplugintest.h"

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using yloader::UniqueId;
using yloader::UniqueIdPtr;

namespace {
  const wchar_t* const FIRST = L"11111111-1111-1111-1111-111111111111";
  const wchar_t* const SECOND = L"22222222-2222-2222-2222-222222222222";
  const wchar_t* const MISSING = L"33333333-3333-3333-3333-333333333333";

  // The selected id, or an empty string if none is. The plugins themselves don't
  // matter here, only their ids.
  std::wstring selected(const std::vector<const wchar_t*>& loaded, const wchar_t* chosen) {
    YDataSourcePlugins plugins;
    for (const wchar_t* id : loaded) {
      plugins.insert({ UniqueId(id), YDataSourcePluginPtr() });
    }
    const UniqueIdPtr id = plugins.getSelected(chosen ? std::make_shared<UniqueId>(chosen) : nullptr);
    return id ? *id : std::wstring();
  }
}

namespace tests
{
  TEST_CLASS(DataSourceTests)
  {
  public:

    TEST_METHOD(NoDataSourceIsSelectedWithoutPlugins) {
      Assert::AreEqual(std::wstring(), selected({}, nullptr));
    }

    TEST_METHOD(TheOnlyDataSourceIsSelected) {
      Assert::AreEqual(std::wstring(FIRST), selected({ FIRST }, nullptr));
    }

    TEST_METHOD(NoneOfSeveralDataSourcesIsSelected) {
      Assert::AreEqual(std::wstring(), selected({ FIRST, SECOND }, nullptr));
    }

    TEST_METHOD(TheChosenDataSourceStays) {
      Assert::AreEqual(std::wstring(FIRST), selected({ FIRST }, FIRST));
      Assert::AreEqual(std::wstring(SECOND), selected({ FIRST, SECOND }, SECOND));
    }

    TEST_METHOD(TheChosenDataSourceStaysIfItsPluginIsMissing) {
      Assert::AreEqual(std::wstring(MISSING), selected({}, MISSING));
      Assert::AreEqual(std::wstring(MISSING), selected({ FIRST }, MISSING));
      Assert::AreEqual(std::wstring(MISSING), selected({ FIRST, SECOND }, MISSING));
    }
  };
}
