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

// Tests for finding a new version to offer: which one is offered, and what
// happens with a wrong answer. Nothing goes out to the network, the YLoader
// website is a server inside the tests.

#include "pch.h"

#include "testserver.h"
#include <afxwin.h>
#include <boost/algorithm/string.hpp>
#include <httprequest.h>
#include <misc.h>
#include <thread.h>
#include <Updater.h>

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using yloader::Version;

namespace {
  constexpr const char* VERSIONS = R"({"versions": [
    {"version": "6.1", "release_date": "2027-01-10T12:00:00", "description": "First", "update_url": "https://www.yloader.com/dload/"},
    {"version": "6.2 Beta 1", "release_date": "2027-03-01T12:00:00", "description": "Test this", "update_url": "https://www.yloader.com/beta/"},
    {"version": "6.1.1", "release_date": "2027-02-01T12:00:00", "description": "Second", "update_url": "https://www.yloader.com/dload/"}
  ]})";

  // the name of the version offered, empty if there is none
  std::wstring offered(const std::string& content, const wchar_t* current, bool includeBetas = true, const wchar_t* skipped = L"") {
    const AvailableVersions versions(content);
    const VersionInfo* newest = versions.newest(Version(current), includeBetas, SkippedVersions(skipped));
    return newest ? newest->getVersion().toString() : L"";
  }

  // a list with only one version, made of these fields
  AvailableVersions oneVersion(const std::string& fields) {
    return AvailableVersions("{\"versions\": [{" + fields + "}]}");
  }

  class TestHandler : public UpdaterHandler {
   private:
    Updater m_updater;
    std::wstring m_result;

   public:
    TestHandler(const std::wstring& address)
        : m_updater(*this, L"en_us", StringSettable(L"http://" + address), StringSettable()) {}

    void checkingForUpdate() override {}
    void updateChecked() override {
      const VersionInfo* newest = m_updater.getVersions()->newest(Version(L"6.0.0.12"), true);
      m_result = newest ? newest->getVersion().toString() : L"none";
    }
    void updateError(const std::wstring& error) override { m_result = L"error: " + error; }

    std::wstring check(const ProxySettings& proxy = ProxySettings()) {
      m_updater.setProxy(proxy);
      m_updater.start();
      m_updater.waitForThread();
      return m_result;
    }
  };
}

namespace {
  // counts the calls
  class CountingHandler : public UpdaterHandler {
   public:
    std::atomic<int> m_checking = 0;
    std::atomic<int> m_ended = 0;

    void checkingForUpdate() override { ++m_checking; }
    void updateChecked() override { ++m_ended; }
    void updateError(const std::wstring&) override { ++m_ended; }
  };

  // a website that doesn't answer until this is destroyed
  class SilentServer {
   private:
    std::promise<void> m_asked;
    std::promise<void> m_answer;
    TestServer m_server;

   public:
    SilentServer() : m_server([this](const std::string&) {
      m_asked.set_value();
      m_answer.get_future().wait();
      return TestServer::response("200 OK", "", VERSIONS);
    }) {}
    ~SilentServer() { m_answer.set_value(); }

    std::wstring address() const { return L"http://" + m_server.address(); }
    void waitForRequest() { m_asked.get_future().wait(); }
  };
}

namespace tests
{
  TEST_CLASS(UpdaterTests)
  {
  public:

    TEST_METHOD(OffersTheNewestVersion) {
      Assert::AreEqual(L"6.2 Beta 1", offered(VERSIONS, L"6.0.0.12").c_str());
      Assert::AreEqual(L"", offered(VERSIONS, L"6.2 Beta 1").c_str());
      Assert::AreEqual(L"", offered(VERSIONS, L"6.3").c_str());
    }

    TEST_METHOD(WithoutBetasOffersTheNewestStableVersion) {
      Assert::AreEqual(L"6.1.1", offered(VERSIONS, L"6.1", false).c_str());
      Assert::AreEqual(L"", offered(VERSIONS, L"6.1.1", false).c_str());
      Assert::AreEqual(L"6.1.1", offered(R"({"versions": [{"version": "6.2 RC 1"}, {"version": "6.1.1"}]})", L"6.1", false).c_str());
    }

    TEST_METHOD(SkipsOnlyTheSkippedVersion) {
      Assert::AreEqual(L"", offered(VERSIONS, L"6.1", false, L"6.1.1").c_str());
      Assert::AreEqual(L"6.2 Beta 1", offered(VERSIONS, L"6.1", true, L"6.1.1").c_str());
      Assert::AreEqual(L"6.3", offered(R"({"versions": [{"version": "6.3"}]})", L"6.1", true, L"6.1.1").c_str());
      Assert::AreEqual(L"6.1.1", offered(R"({"versions": [{"version": "6.2"}, {"version": "6.1.1"}]})", L"6.1", true, L"6.2").c_str());
      Assert::AreEqual(L"", offered(R"({"versions": [{"version": "6.2"}, {"version": "6.1.1"}]})", L"6.1", true, L"6.2;6.1.1").c_str());
    }

    TEST_METHOD(BetasAndReleaseCandidatesCannotBeSkipped) {
      Assert::AreEqual(L"6.2 Beta 1", offered(VERSIONS, L"6.1", true, L"6.2 Beta 1").c_str());
      Assert::AreEqual(L"6.2 Beta 1", offered(VERSIONS, L"6.1", true, L"6.1.1;6.2 Beta 1").c_str());
      Assert::AreEqual(L"6.1.1", offered(VERSIONS, L"6.1", false, L"6.2 Beta 1").c_str());
      Assert::AreEqual(L"", offered(VERSIONS, L"6.1", false, L"6.1.1;6.2 Beta 1").c_str());
      Assert::AreEqual(L"6.2 RC 1", offered(R"({"versions": [{"version": "6.2 RC 1"}]})", L"6.1", true, L"6.2 RC 1").c_str());

      SkippedVersions skipped(L"6.1.1;6.2 Beta 1;6.2 RC 1");
      Assert::IsFalse(skipped.contains(Version(L"6.2 Beta 1")));
      skipped.set(Version(L"6.2 Beta 2"), true);
      Assert::AreEqual(L"6.1.1", skipped.toString().c_str());
    }

    TEST_METHOD(OffersWhatComesAfterABeta) {
      const auto offeredAfter = [](const wchar_t* current, const std::string& newVersion) {
        return offered("{\"versions\": [{\"version\": \"" + newVersion + "\"}]}", current);
      };
      Assert::AreEqual(L"6.2 Beta 2", offeredAfter(L"6.2 Beta 1", "6.2 Beta 2").c_str());
      Assert::AreEqual(L"6.2 RC 1", offeredAfter(L"6.2 Beta 1", "6.2 RC 1").c_str());
      Assert::AreEqual(L"6.2", offeredAfter(L"6.2 Beta 1", "6.2").c_str());
      Assert::AreEqual(L"6.2", offeredAfter(L"6.2 RC 1", "6.2").c_str());
      Assert::AreEqual(L"", offeredAfter(L"6.2 Beta 1", "6.1.1").c_str());
      Assert::AreEqual(L"", offeredAfter(L"6.2", "6.2 RC 1").c_str());
    }

    TEST_METHOD(SkippedVersionsAreSavedAsText) {
      SkippedVersions skipped;
      Assert::AreEqual(L"", skipped.toString().c_str());

      skipped.set(Version(L"6.2"), true);
      skipped.set(Version(L"6.1.0"), true);
      skipped.set(Version(L"6.1"), true);
      Assert::AreEqual(L"6.1;6.2", skipped.toString().c_str());

      SkippedVersions loaded(skipped.toString());
      Assert::IsTrue(loaded.contains(Version(L"6.1")));
      loaded.set(Version(L"6.1"), false);
      Assert::IsFalse(loaded.contains(Version(L"6.1")));
      Assert::AreEqual(L"6.2", loaded.toString().c_str());

      // changed by hand
      Assert::AreEqual(L"6.1;6.3", SkippedVersions(L" 6.3;;abc;6.2 Preview 1;6.1 ;").toString().c_str());
    }

    TEST_METHOD(ReadsAllTheFields) {
      const AvailableVersions versions(VERSIONS);
      const VersionInfo* beta = versions.newest(Version(L"6.1"), true);
      Assert::AreEqual(L"6.2 Beta 1", beta->getVersion().toString().c_str());
      Assert::AreEqual(L"Test this", beta->getDescription().c_str());
      Assert::AreEqual(L"https://www.yloader.com/beta/", beta->getDownloadUrl().c_str());
      Assert::AreEqual(L"2027-Mar-01 12:00:00", beta->getReleaseDate()->to_simple_string().c_str());
    }

    TEST_METHOD(OnlyTheVersionIsRequired) {
      const AvailableVersions versions = oneVersion(R"("version": "6.2")");
      const VersionInfo* version = versions.newest(Version(L"6.1"), false);
      Assert::IsNotNull(version);
      Assert::IsTrue(version->getReleaseDate() == nullptr);
      Assert::AreEqual(L"", version->getDescription().c_str());
      Assert::AreEqual(L"https://www.yloader.com/dload/", version->getDownloadUrl().c_str());
    }

    TEST_METHOD(AcceptsWrongFields) {
      const AvailableVersions versions = oneVersion(R"("version": "6.2", "release_date": "soon", "description": 5, "update_url": "file.exe")");
      const VersionInfo* version = versions.newest(Version(L"6.1"), false);
      Assert::IsNotNull(version);
      Assert::IsTrue(version->getReleaseDate() == nullptr);
      Assert::AreEqual(L"", version->getDescription().c_str());
      Assert::AreEqual(L"https://www.yloader.com/dload/", version->getDownloadUrl().c_str());
    }

    // a newer website can have more in the file
    TEST_METHOD(IgnoresUnknownFields) {
      Assert::AreEqual(L"6.2", offered(R"({"format": 2, "versions": [{"version": "6.2", "type": "beta", "beta": true, "title": "Other", "files": [{"size": 5}]}]})",
        L"6.1", false).c_str());
    }

    TEST_METHOD(LeavesOutEntriesThatItCannotRead) {
      Assert::AreEqual(L"6.2 Beta 1", offered(R"({"versions": [5, null, [], {}, {"version": "x"}, {"version": 7}, {"version": 7.1}, {"version": null},
        {"version": ["7.0"]}, {"version": "7.0 Preview 1"}, {"version": "7.0.0.100"}, {"version": "7.99999999999999999999"}, {"version": ""},
        {"version": "6.2 Beta 1"}, {"version": "6.1.1"}]})", L"6.1").c_str());
    }

    TEST_METHOD(AcceptsVeryDeepNesting) {
      constexpr size_t DEPTH = 100000;
      const std::string deep = std::string(DEPTH, '[') + std::string(DEPTH, ']');
      Assert::AreEqual(L"6.2", offered("{\"versions\": [" + deep + ", {\"version\": " + deep + "}, {\"version\": \"6.2\", \"description\": " + deep + "}]}", L"6.1").c_str());
      Assert::ExpectException<std::exception>([] { AvailableVersions versions(std::string(DEPTH, '[')); });
    }

    TEST_METHOD(RefusesOtherAnswers) {
      for (const char* content : { "", "<html></html>", "[]", "{}", R"({"versions": 5})", R"({"version": "6.2"})", R"({"versions": [)", R"({"versions": {"version": "6.2"}})", R"({"versions": null})",
        R"({"versions": [{"version": "6.2"}], "x": 1e999999})", "{\"versions\": [{\"version\": \"6.2\xff\"}]}", "null", "5", "\"6.2\"" }) {
        Assert::ExpectException<std::exception>([content] { AvailableVersions versions(content); });
      }
    }

    TEST_METHOD(RefusesAListWithoutAVersionThatItCanRead) {
      for (const char* content : { R"({"versions": []})", R"({"versions": [5, {"version": "7.0 Preview 1"}]})" }) {
        Assert::ExpectException<std::exception>([content] { AvailableVersions versions(content); });
      }
    }

    TEST_METHOD(ReadsTheVersionsFromTheWebsite) {
      TestServer server([](const std::string&) { return TestServer::response("200 OK", "", VERSIONS); });
      Assert::AreEqual(L"6.2 Beta 1", TestHandler(server.address()).check().c_str());
      Assert::IsTrue(server.request().find("GET /updates.json?") == 0);
    }

    TEST_METHOD(FollowsARedirect) {
      TestServer server([](const std::string& request) {
        return request.find("GET /moved") == 0
          ? TestServer::response("200 OK", "", VERSIONS)
          : TestServer::response("301 Moved Permanently", "Location: /moved\r\n");
      });
      Assert::AreEqual(L"6.2 Beta 1", TestHandler(server.address()).check().c_str());
    }

    // the proxy is a server in the test that answers in place of the website,
    // which doesn't exist
    TEST_METHOD(ChecksThroughTheProxy) {
      TestServer proxy([](const std::string& request) {
        return request.find("Proxy-Authorization: Basic dXNlcjpzZWNyZXQ=\r\n") != std::string::npos  // user:secret
          ? TestServer::response("200 OK", "", VERSIONS)
          : TestServer::response("407 Proxy Authentication Required", "Proxy-Authenticate: Basic realm=\"test\"\r\n");
      });
      Assert::AreEqual(L"6.2 Beta 1", TestHandler(L"updates.test").check({ proxy.address(), L"user", L"secret" }).c_str());
      Assert::AreEqual(L"error: The proxy server refused the user name or password (error 407), check them in the settings",
        TestHandler(L"updates.test").check({ proxy.address(), L"user", L"wrong" }).c_str());
      Assert::IsTrue(proxy.request().find("GET http://updates.test/updates.json?") == 0);
    }

    TEST_METHOD(ReportsAProxyThatIsNotRunning) {
      const std::wstring closedAddress = TestServer([](const std::string&) { return std::string(); }).address();
      Assert::AreEqual(L"error: Can't connect to the proxy server, check its address in the settings",
        TestHandler(L"updates.test").check({ closedAddress, L"", L"" }).c_str());
    }

    // as when YLoader is closed during the check
    TEST_METHOD(StopsWithoutWaitingForTheAnswer) {
      SilentServer server;
      CountingHandler handler;
      const auto start = std::chrono::steady_clock::now();
      {
        Updater updater(handler, L"en_us", StringSettable(server.address()), StringSettable());
        updater.start();
        server.waitForRequest();
        updater.stop();
      }
      Assert::IsTrue(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
      Assert::AreEqual(1, handler.m_checking.load());
      Assert::AreEqual(0, handler.m_ended.load());
    }

    TEST_METHOD(DoesNothingIfStoppedBeforeTheCheck) {
      TestServer server([](const std::string&) { return TestServer::response("200 OK", "", VERSIONS); });
      CountingHandler handler;
      {
        Updater updater(handler, L"en_us", StringSettable(L"http://" + server.address()), StringSettable());
        updater.stop();
        updater.start();
      }
      Assert::AreEqual(0, handler.m_checking.load());
      Assert::AreEqual(0, handler.m_ended.load());
    }

    TEST_METHOD(ReportsErrors) {
      TestServer missing([](const std::string&) { return TestServer::response("404 Not Found"); });
      Assert::AreEqual(L"error: HTTP response error", TestHandler(missing.address()).check().c_str());

      TestServer page([](const std::string&) { return TestServer::response("200 OK", "", "<html>One moment, please...</html>"); });
      Assert::AreEqual(L"error: The answer from the YLoader website is not a list of versions", TestHandler(page.address()).check().c_str());
    }
  };
}
