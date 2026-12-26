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

// Tests for downloading through a proxy server. The proxy is a socket in the
// test, which checks the user name and password, keeps the request it gets, and
// answers in place of the real server. Nothing goes out to the network: the
// server names end in .test, which don't exist, so the downloads can only work
// through the proxy.

#include "pch.h"

#include "testserver.h"
#include <boost/algorithm/string.hpp>
#include <httprequest.h>
#include "yahooplugintest.h"

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {
  // user:secret in base64
  constexpr const char* USER_AUTHORIZATION = "Proxy-Authorization: Basic dXNlcjpzZWNyZXQ=\r\n";

  bool contains(const std::string& str, const std::string& part) { return str.find(part) != std::string::npos; }

  // If authorization is not empty, it refuses the requests without that header
  class TestProxy : public TestServer {
   public:
    TestProxy(const std::string& authorization = "", const std::string& content = "data")
        : TestServer([=](const std::string& request) {
            return contains(request, authorization)
              ? response("200 OK", "", content)
              : response("407 Proxy Authentication Required", "Proxy-Authenticate: Basic realm=\"test\"\r\n");
          }) {}
  };

  // returns the request received by the proxy
  std::string download(const std::wstring& userName, const std::wstring& password) {
    TestProxy proxy;
    CurlHTTPRequest request(L"server.test");
    try {
      auto data = request.get(L"/prices", L"", L"", proxy.address(), userName, password, 5);
      Assert::AreEqual(std::string("data"), *data);
    }
    catch (const InternetException& e) {
      Assert::Fail(e.message().c_str());
    }
    return proxy.request();
  }

  // downloads through a proxy that needs the user name "user" and the password
  // "secret", returns the http error, 0 if none
  unsigned int downloadWithPassword(const std::wstring& userName, const std::wstring& password) {
    TestProxy proxy(USER_AUTHORIZATION);
    CurlHTTPRequest request(L"server.test");
    try {
      auto data = request.get(L"/prices", L"", L"", proxy.address(), userName, password, 5);
      Assert::AreEqual(std::string("data"), *data);
      return 0;
    }
    catch (const InternetException& e) {
      Assert::IsTrue(e.errorType() == InternetException::PROXY_ERROR);
      return e.httpResponseCode();
    }
  }

  // an https download that fails, returns the error
  InternetException failedHttpsDownload(const std::wstring& proxyAddress, const std::wstring& password) {
    CurlHTTPRequest request(L"server.test", false);
    try {
      request.get(L"/prices", L"", L"", proxyAddress, L"user", password, 5);
    }
    catch (const InternetException& e) {
      return e;
    }
    Assert::Fail(L"no error");
  }

  // an address where nothing listens
  std::wstring closedAddress() { return TestProxy().address(); }

  // returns the error of a download with the Yahoo plugin that fails because of
  // the proxy
  std::wstring yahooPluginError() {
    bool error = false;
    YPluginString data(yahooPlugin()->getData(L"MSFT", yloader::DateRange(), daily, true, error), yahooPlugin().get());
    Assert::IsTrue(error);
    Assert::IsFalse(yahooPlugin()->isSymbolError());
    return data.to_wstring();
  }

  // The settings of the plugin are shared by all the tests, so this clears them
  // at the end
  class PluginSettings {
   private:
    static void set(const std::wstring& address, const std::wstring& userName, const std::wstring& password, const wchar_t* server) {
      yahooPlugin()->setProxyServerAddress(address.c_str());
      yahooPlugin()->setProxyServerUserName(userName.c_str());
      yahooPlugin()->setProxyServerPassword(password.c_str());
      SetEnvironmentVariable(L"YLOADER_TEST_SERVER", server);
    }

   public:
    PluginSettings(const std::wstring& address, const std::wstring& userName, const std::wstring& password) {
      set(address, userName, password, L"yahoo.test");
    }
    ~PluginSettings() { set(L"", L"", L"", nullptr); }
  };
}

namespace tests
{
  TEST_CLASS(ProxyTests)
  {
  public:

    TEST_METHOD(DownloadsThroughTheProxy) {
      const std::string request = download(L"", L"");
      Assert::IsTrue(contains(request, "GET http://server.test/prices HTTP/1.1\r\n"));
      Assert::IsFalse(contains(request, "Proxy-Authorization"));
    }

    TEST_METHOD(SendsTheUserNameAndPassword) {
      Assert::IsTrue(contains(download(L"user", L"secret"), USER_AUTHORIZATION));
    }

    TEST_METHOD(DownloadsWithTheRightPassword) {
      Assert::AreEqual(0u, downloadWithPassword(L"user", L"secret"));
    }

    TEST_METHOD(IsRefusedWithAWrongPassword) {
      Assert::AreEqual(407u, downloadWithPassword(L"user", L"wrong"));
    }

    TEST_METHOD(IsRefusedWithoutAPassword) {
      Assert::AreEqual(407u, downloadWithPassword(L"", L""));
    }

    // For https, as used by Yahoo, the proxy only connects to the server, and
    // doesn't see the request. It's not a real https server, so the download
    // fails after that.
    TEST_METHOD(HttpsConnectsThroughTheProxy) {
      TestProxy proxy(USER_AUTHORIZATION);
      CurlHTTPRequest request(L"server.test", false);
      Assert::ExpectException<InternetException>([&] {
        request.get(L"/prices", L"", L"", proxy.address(), L"user", L"secret", 5);
      });

      const std::string received = proxy.request();
      Assert::IsTrue(contains(received, "CONNECT server.test:443 HTTP/1.1\r\n"));
      Assert::IsTrue(contains(received, USER_AUTHORIZATION));
    }

    TEST_METHOD(HttpsIsRefusedWithAWrongPassword) {
      TestProxy proxy(USER_AUTHORIZATION);
      const InternetException error = failedHttpsDownload(proxy.address(), L"wrong");
      Assert::IsTrue(error.errorType() == InternetException::PROXY_ERROR);
      Assert::AreEqual(407u, error.httpResponseCode());
    }

    TEST_METHOD(ReportsAProxyThatIsNotRunning) {
      const InternetException error = failedHttpsDownload(closedAddress(), L"secret");
      Assert::IsTrue(error.errorType() == InternetException::PROXY_ERROR);
      Assert::AreEqual(0u, error.httpResponseCode());
    }

    // the proxy works, but it can't connect to the server
    TEST_METHOD(AServerThatIsNotRunningIsNotAProxyError) {
      TestServer proxy([](const std::string&) { return TestServer::response("502 Bad Gateway"); });
      Assert::IsFalse(failedHttpsDownload(proxy.address(), L"secret").errorType() == InternetException::PROXY_ERROR);
    }

    TEST_METHOD(YahooPluginStopsAfterAWrongPassword) {
      TestProxy proxy(USER_AUTHORIZATION);
      PluginSettings settings(proxy.address(), L"user", L"wrong");
      Assert::AreEqual(L"The proxy server refused the user name or password (error 407), check them in the settings"s, yahooPluginError());
      Assert::AreEqual(1, proxy.count());
    }

    TEST_METHOD(YahooPluginStopsIfTheProxyIsNotRunning) {
      PluginSettings settings(closedAddress(), L"user", L"secret");
      Assert::AreEqual(L"Can't connect to the proxy server, check its address in the settings"s, yahooPluginError());
    }

// only the Debug plugin can use a test server
#ifdef _DEBUG
    TEST_METHOD(YahooPluginReportsAnEmptyAnswer) {
      // a connection closed without an answer, and an answer without data
      for (const std::string answer : {std::string(), TestServer::response("200 OK")}) {
        TestServer proxy([=](const std::string&) { return answer; });
        PluginSettings settings(proxy.address(), L"", L"");

        bool error = false;
        YPluginString data(yahooPlugin()->getData(L"MSFT", yloader::DateRange(), daily, true, error), yahooPlugin().get());
        Assert::IsTrue(error);
        Assert::AreEqual(L"No answer from the server", data.to_wstring());
      }
    }

    TEST_METHOD(YahooPluginDownloadsThroughTheProxy) {
      const std::string prices = R"({"chart":{"result":[{"timestamp":[1704205800]}],"error":null}})";
      TestProxy proxy(USER_AUTHORIZATION, prices);
      PluginSettings settings(proxy.address(), L"user", L"secret");

      bool error = true;
      YPluginString data(yahooPlugin()->getData(L"MSFT", yloader::DateRange(), daily, true, error), yahooPlugin().get());

      Assert::IsFalse(error, data);
      Assert::AreEqual(yloader::s2ws(prices).c_str(), data.to_wstring());
      Assert::IsTrue(contains(proxy.request(), "GET http://yahoo.test/v8/finance/chart/MSFT?"));
    }
#endif
  };
}
