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

#include <winsock2.h>
#include <atomic>
#include <future>
#include <boost/algorithm/string.hpp>
#include <httprequest.h>
#include "yahooplugintest.h"

#include "CppUnitTest.h"

#pragma comment(lib, "ws2_32.lib")

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {
  // user:secret in base64
  constexpr const char* USER_AUTHORIZATION = "Proxy-Authorization: Basic dXNlcjpzZWNyZXQ=\r\n";

  bool contains(const std::string& str, const std::string& part) { return str.find(part) != std::string::npos; }

  // If authorization is not empty, it refuses the requests without that header
  class TestProxy {
   private:
    SOCKET m_listener = INVALID_SOCKET;
    unsigned short m_port = 0;
    std::atomic<bool> m_stop = false;
    std::future<std::string> m_firstRequest;

    static std::string answer(SOCKET client, const std::string& authorization, const std::string& content) {
      std::string request;
      char buffer[1000];
      int size = 0;
      while (request.find("\r\n\r\n") == std::string::npos && (size = recv(client, buffer, sizeof(buffer), 0)) > 0) {
        request.append(buffer, size);
      }
      const std::string response = contains(request, authorization)
        ? "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(content.length()) + "\r\nConnection: close\r\n\r\n" + content
        : "HTTP/1.1 407 Proxy Authentication Required\r\nProxy-Authenticate: Basic realm=\"test\"\r\n"
          "Content-Length: 0\r\nConnection: close\r\n\r\n";
      send(client, response.c_str(), (int)response.length(), 0);
      closesocket(client);
      return request;
    }

    // Answers all the requests until stopped, because the plugin retries, and
    // returns the first one
    std::string run(const std::string& authorization, const std::string& content) {
      std::string first;
      while (!m_stop) {
        fd_set sockets;
        FD_ZERO(&sockets);
        FD_SET(m_listener, &sockets);
        timeval timeout = {0, 10000};
        if (select(0, &sockets, 0, 0, &timeout) == 1) {
          const std::string request = answer(accept(m_listener, 0, 0), authorization, content);
          if (first.empty()) {
            first = request;
          }
        }
      }
      return first;
    }

   public:
    TestProxy(const std::string& authorization = "", const std::string& content = "data") {
      WSADATA data;
      WSAStartup(MAKEWORD(2, 2), &data);

      m_listener = socket(AF_INET, SOCK_STREAM, 0);
      sockaddr_in address = {};
      address.sin_family = AF_INET;
      address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      int length = sizeof(address);
      bind(m_listener, (sockaddr*)&address, length);
      listen(m_listener, 5);
      getsockname(m_listener, (sockaddr*)&address, &length);
      m_port = ntohs(address.sin_port);

      m_firstRequest = std::async(std::launch::async, &TestProxy::run, this, authorization, content);
    }

    ~TestProxy() {
      m_stop = true;
      if (m_firstRequest.valid()) {
        m_firstRequest.wait();
      }
      closesocket(m_listener);
      WSACleanup();
    }

    std::wstring address() const { return L"127.0.0.1:" + std::to_wstring(m_port); }

    // stops the proxy, and returns the first request, empty if there was none
    std::string request() {
      m_stop = true;
      return m_firstRequest.get();
    }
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
      Assert::IsTrue(e.errorType() == InternetException::HTTP_RESPONSE_ERROR);
      return e.httpResponseCode();
    }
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

// only the Debug plugin can use a test server
#ifdef _DEBUG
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
