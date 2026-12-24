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

// Tests for downloading through a proxy server (CurlHTTPRequest::get). The
// proxy is a socket in the test, which keeps the request it gets and answers
// it. Nothing goes out to the network.

#include "pch.h"

#include <winsock2.h>
#include <future>
#include <boost/algorithm/string.hpp>
#include <httprequest.h>

#include "CppUnitTest.h"

#pragma comment(lib, "ws2_32.lib")

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {
  // answers a single request
  class TestProxy {
   private:
    SOCKET m_listener = INVALID_SOCKET;
    unsigned short m_port = 0;
    std::future<std::string> m_request;

    static std::string answer(SOCKET listener) {
      // so that the test fails, and doesn't hang, if nothing connects
      fd_set sockets;
      FD_ZERO(&sockets);
      FD_SET(listener, &sockets);
      timeval timeout = {5, 0};
      if (select(0, &sockets, 0, 0, &timeout) != 1) {
        return "";
      }

      SOCKET client = accept(listener, 0, 0);
      std::string request;
      char buffer[1000];
      int size = 0;
      while (request.find("\r\n\r\n") == std::string::npos && (size = recv(client, buffer, sizeof(buffer), 0)) > 0) {
        request.append(buffer, size);
      }
      const std::string response = "HTTP/1.1 200 OK\r\nContent-Length: 4\r\nConnection: close\r\n\r\ndata";
      send(client, response.c_str(), (int)response.length(), 0);
      closesocket(client);
      return request;
    }

   public:
    TestProxy() {
      WSADATA data;
      WSAStartup(MAKEWORD(2, 2), &data);

      m_listener = socket(AF_INET, SOCK_STREAM, 0);
      sockaddr_in address = {};
      address.sin_family = AF_INET;
      address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      int length = sizeof(address);
      bind(m_listener, (sockaddr*)&address, length);
      listen(m_listener, 1);
      getsockname(m_listener, (sockaddr*)&address, &length);
      m_port = ntohs(address.sin_port);

      m_request = std::async(std::launch::async, answer, m_listener);
    }

    ~TestProxy() {
      if (m_request.valid()) {
        m_request.wait();
      }
      closesocket(m_listener);
      WSACleanup();
    }

    std::wstring address() const { return L"127.0.0.1:" + std::to_wstring(m_port); }

    // empty if there was none
    std::string request() { return m_request.get(); }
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

  bool contains(const std::string& str, const std::string& part) { return str.find(part) != std::string::npos; }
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
      // user:secret in base64
      Assert::IsTrue(contains(download(L"user", L"secret"), "Proxy-Authorization: Basic dXNlcjpzZWNyZXQ=\r\n"));
    }
  };
}
