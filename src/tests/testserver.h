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

// A small http server inside the tests, on a free port of this computer

#pragma once

#include <winsock2.h>
#include <atomic>
#include <functional>
#include <future>
#include <string>

#pragma comment(lib, "ws2_32.lib")

class TestServer {
 public:
  // gets the request, returns the whole answer
  using Handler = std::function<std::string(const std::string& request)>;

 private:
  SOCKET m_listener = INVALID_SOCKET;
  unsigned short m_port = 0;
  std::atomic<bool> m_stop = false;
  std::atomic<int> m_count = 0;
  std::future<std::string> m_firstRequest;

  static std::string answer(SOCKET client, const Handler& handler) {
    std::string request;
    char buffer[1000];
    int size = 0;
    while (request.find("\r\n\r\n") == std::string::npos && (size = recv(client, buffer, sizeof(buffer), 0)) > 0) {
      request.append(buffer, size);
    }
    const std::string response = handler(request);
    send(client, response.c_str(), (int)response.length(), 0);
    closesocket(client);
    return request;
  }

  // Answers all the requests until stopped, because the plugin retries, and
  // returns the first one
  std::string run(const Handler& handler) {
    std::string first;
    while (!m_stop) {
      fd_set sockets;
      FD_ZERO(&sockets);
      FD_SET(m_listener, &sockets);
      timeval timeout = {0, 10000};
      if (select(0, &sockets, 0, 0, &timeout) == 1) {
        const std::string request = answer(accept(m_listener, 0, 0), handler);
        if (first.empty()) {
          first = request;
        }
        ++m_count;
      }
    }
    return first;
  }

 public:
  TestServer(const Handler& handler) {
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

    m_firstRequest = std::async(std::launch::async, &TestServer::run, this, handler);
  }

  ~TestServer() {
    m_stop = true;
    if (m_firstRequest.valid()) {
      m_firstRequest.wait();
    }
    closesocket(m_listener);
    WSACleanup();
  }

  std::wstring address() const { return L"127.0.0.1:" + std::to_wstring(m_port); }

  // the number of requests answered so far
  int count() const { return m_count; }

  // stops the server, and returns the first request, empty if there was none
  std::string request() {
    m_stop = true;
    return m_firstRequest.get();
  }

  // an answer with a status such as "200 OK", extra headers that end in \r\n,
  // and a body
  static std::string response(const std::string& status, const std::string& headers = "", const std::string& body = "") {
    return "HTTP/1.1 " + status + "\r\n" + headers + "Content-Length: " + std::to_string(body.length()) +
      "\r\nConnection: close\r\n\r\n" + body;
  }
};
