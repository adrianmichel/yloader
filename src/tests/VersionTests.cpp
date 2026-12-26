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
// number used by Windows.

#include "pch.h"

#include <misc.h>

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using yloader::Version;

namespace {
  std::wstring name(const wchar_t* version) {
    return Version(version).toString();
  }

  std::wstring windowsNumber(const wchar_t* version) {
    const auto number = Version(version).getWindowsNumber();
    return std::to_wstring(number[0]) + L"." + std::to_wstring(number[1]) + L"." + std::to_wstring(number[2]) + L"." + std::to_wstring(number[3]);
  }
}

namespace tests
{
  TEST_CLASS(VersionTests)
  {
  public:

    TEST_METHOD(VersionsAreInOrder) {
      const wchar_t* const versions[] = { L"5.0.1.9", L"6.0", L"6.0.0.12", L"6.0.1", L"6.1", L"6.1.1", L"6.1.10", L"6.2 Beta 0", L"6.2 Beta 1",
        L"6.2 Beta 2", L"6.2 Beta 10", L"6.2 RC 1", L"6.2 RC 2", L"6.2", L"6.2.1 Beta 1", L"6.2.1", L"6.10", L"7.0 Beta 1", L"7.0" };
      for (size_t i = 0; i < std::size(versions); ++i) {
        for (size_t j = 0; j < std::size(versions); ++j) {
          const Version a(versions[i]);
          const Version b(versions[j]);
          Assert::AreEqual(i > j, a > b, versions[i]);
          Assert::AreEqual(i == j, a == b, versions[i]);
          Assert::AreEqual(i > j, a.getWindowsNumber() > b.getWindowsNumber(), versions[i]);
        }
      }
    }

    TEST_METHOD(TheNameIsReadBack) {
      for (const wchar_t* version : { L"5.0.1.9", L"6.0", L"6.0.0.12", L"6.0.1", L"6.1", L"6.1.1", L"6.2 Beta 0", L"6.2 Beta 1", L"6.2 Beta 49",
        L"6.2 RC 1", L"6.2.1 RC 12", L"65535.65535.65535" }) {
        Assert::AreEqual(version, name(version).c_str());
      }
    }

    TEST_METHOD(AcceptsOtherWaysToWriteTheSameVersion) {
      Assert::AreEqual(L"6.1", name(L"6.1.0").c_str());
      Assert::IsTrue(Version(L"6.1") == Version(L"6.1.0"));
      Assert::AreEqual(L"6.2 Beta 1", name(L"6.2.0 beta 1").c_str());
      Assert::AreEqual(L"6.2 Beta 1", name(L"6.2 BETA 1").c_str());
      Assert::AreEqual(L"6.2 RC 1", name(L"6.2 rc 1").c_str());
      Assert::AreEqual(L"6.0", name(L"6.0.0.0").c_str());
    }

    TEST_METHOD(RefusesOtherTexts) {
      for (const wchar_t* version : { L"", L"6", L"6.", L".1", L"6.1.", L"6..1", L"6,1", L"-6.1", L"6.1.0.0", L"6.1.0.100", L"6.0.0.12.1", L"6.01",
        L" 6.1", L"6.1 ", L"6.1\n", L"v6.1", L"6.1a", L"6.2 Preview 1", L"6.2 Alpha 1", L"6.2 Beta", L"6.2 Beta1", L"6.2Beta 1", L"6.2  Beta 1",
        L"6.2 Beta 01", L"6.2 Beta 50", L"6.2 RC 50", L"6.2 Beta 100", L"6.2 Beta -1", L"6.2 Beta 1.1", L"6.2 Beta 1 RC 1", L"6.2 (beta)",
        L"6.0 Beta 1", L"6.0.0.12 Beta 1", L"6.1.0.0 Beta 1", L"6.65536", L"65536.1", L"6.99999999999999999999", L"99999999999999999999.1" }) {
        Assert::ExpectException<yloader::VersionException>([version] { Version v(version); }, version);
      }
      const std::wstring longNumber = L"6." + std::wstring(1000000, L'1');
      Assert::ExpectException<yloader::VersionException>([&longNumber] { Version v(longNumber); });
    }

    TEST_METHOD(OnlyBetasAndReleaseCandidatesAreNotStable) {
      Assert::IsTrue(Version(L"6.0.0.12").isStable());
      Assert::IsTrue(Version(L"6.1").isStable());
      Assert::IsTrue(Version(L"6.1.1").isStable());
      Assert::IsFalse(Version(L"6.2 Beta 1").isStable());
      Assert::IsFalse(Version(L"6.2 RC 1").isStable());
      Assert::IsTrue(Version(L"6.2 Beta 1").getType() == Version::Type::BETA);
      Assert::IsTrue(Version(L"6.2 RC 1").getType() == Version::Type::RC);
    }

    TEST_METHOD(CalculatesTheWindowsNumber) {
      Assert::AreEqual(L"6.0.0.12", windowsNumber(L"6.0.0.12").c_str());
      Assert::AreEqual(L"6.1.0.100", windowsNumber(L"6.1").c_str());
      Assert::AreEqual(L"6.1.1.100", windowsNumber(L"6.1.1").c_str());
      Assert::AreEqual(L"6.2.0.0", windowsNumber(L"6.2 Beta 0").c_str());
      Assert::AreEqual(L"6.2.0.1", windowsNumber(L"6.2 Beta 1").c_str());
      Assert::AreEqual(L"6.2.0.49", windowsNumber(L"6.2 Beta 49").c_str());
      Assert::AreEqual(L"6.2.0.50", windowsNumber(L"6.2 RC 0").c_str());
      Assert::AreEqual(L"6.2.0.51", windowsNumber(L"6.2 RC 1").c_str());
      Assert::AreEqual(L"6.2.0.99", windowsNumber(L"6.2 RC 49").c_str());
      Assert::AreEqual(L"6.2.0.100", windowsNumber(L"6.2").c_str());
      Assert::AreEqual(L"6.2.1.100", windowsNumber(L"6.2.1").c_str());
    }

    // versionno.h calculates the name and the Windows number with macros,
    // because the resources need them too
    TEST_METHOD(TheMacrosGiveTheSameResult) {
      Assert::AreEqual(WVERSION_NAME, Version::CURRENT.toString().c_str());
      Assert::IsTrue(Version(WVERSION_NAME) == Version::CURRENT);
      const std::array<unsigned int, 4> fileVersion = { FILEVER };
      Assert::IsTrue(fileVersion == Version::CURRENT.getWindowsNumber());
    }

    TEST_METHOD(TheWebAddressHasNoSpaces) {
      const std::wstring args = yloader::getVersionQueryArgs();
      Assert::IsTrue(args.find(L"version=") == 0);
      Assert::IsTrue(args.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789=,&_") == std::wstring::npos, args.c_str());
    }
  };
}
