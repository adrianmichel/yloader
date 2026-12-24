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

#include "pch.h"

#include "testserver.h"
#include "yahooplugintest.h"
#include <downloading.h>

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {
  constexpr DWORD EVENT_DURATION = 300;  // ms
  constexpr ULONGLONG TIMEOUT = 5000;    // ms

  std::wstring tempFolder() {
    wchar_t path[MAX_PATH + 1] = {};
    GetTempPath(_countof(path), path);
    return path;
  }

  DataParams makeParams(unsigned int connections, bool ignoreErrorSymbols = false) {
    return DataParams(L"", false, ignoreErrorSymbols, L"", yahooPlugin(), tempFolder(), daily, true, true, false,
      COleDateTime(), COleDateTime(), true, true, yloader::iso, false, 0, L"", L"", true,
      DEFAULT_SYMBOL_TIMEOUT, false, DEFAULT_HANDLING_INVALID_DATA, false, DEFAULT_SKIP_MISSING_PRICES, connections, DEFAULT_WAIT_WHEN_REFUSED, false, L"",
      CharactersMapping(), DEFAULT_FIELD_SEPARATOR, DEFAULT_VOLUME_MULTIPLIER, L"", L"-", L"", L"", DEFAULT_EXTENSION, false, L"",
      false, true, DEFAULT_FIXED_DECIMALS_COUNT, DEFAULT_DECIMAL_SEPARATOR);
  }

  // Keeps the connection busy for a while on each event
  class SlowEventSink : public YahooEventSink {
   private:
    std::atomic<int> m_started = 0;
    std::atomic<int> m_finished = 0;

   public:
    void event(const YahooEvent&) override {
      ++m_started;
      Sleep(EVENT_DURATION);
      ++m_finished;
    }

    int started() const { return m_started; }
    int finished() const { return m_finished; }
  };

  // A session with all the symbols ignored, so it doesn't need the internet.
  // It still sends an event for each symbol.
  class Session {
   private:
    SlowEventSink m_sink;
    std::shared_ptr<CDownloading> m_downloading;

   public:
    Session(int symbolCount, unsigned int connections) {
      auto symbols = std::make_shared<StrList>();
      auto ignored = std::make_shared<yloader::UniqueSymbolsSet>();
      for (int n = 0; n < symbolCount; n++) {
        const std::wstring symbol = L"symbol" + std::to_wstring(n);
        symbols->push_back(symbol);
        ignored->add(symbol);
      }

      auto events = std::make_shared<YahooEventDelegator>();
      events->addSink(&m_sink);

      m_downloading = std::make_shared<CDownloading>(makeParams(connections), nullptr, symbols, ignored,
        std::make_shared<SymbolsListIterator>(symbols.get()), events);
      m_downloading->start();
    }

    const SlowEventSink& sink() const { return m_sink; }
    bool isRunning() const { return m_downloading->isRunning(); }
    void cancel() { m_downloading->cancel(); }
    void destroy() { m_downloading.reset(); }
  };

  template <typename Condition>
  bool waitUntil(Condition condition) {
    for (const ULONGLONG start = GetTickCount64(); !condition(); Sleep(1)) {
      if (GetTickCount64() - start > TIMEOUT) {
        return false;
      }
    }
    return true;
  }

// only the Debug plugin can use a test server
#ifdef _DEBUG
  // Has an error for most symbols, and no data for the others
  std::string refuse(const std::string& request) {
    if (request.find("/ERR401?") != std::string::npos) {
      return TestServer::response("401 Unauthorized");
    }
    if (request.find("/ERR429?") != std::string::npos) {
      return TestServer::response("429 Too Many Requests");
    }
    if (request.find("/ERR500?") != std::string::npos) {
      return TestServer::response("500 Internal Server Error");
    }
    if (request.find("/UNREADABLE?") != std::string::npos) {
      return TestServer::response("200 OK", "", "<html></html>");
    }
    if (request.find("/DROPPED?") != std::string::npos) {
      return "";
    }
    if (request.find("/CUTOFF?") != std::string::npos) {
      // much less than the server says it sends
      return "HTTP/1.1 200 OK\r\nContent-Length: 1000\r\n\r\n{";
    }
    return TestServer::response("404 Not Found");
  }

  // Downloads with the Yahoo plugin from a server in the test
  class YahooSession {
   private:
    TestServer m_server;
    SymbolsList m_errorSymbols;
    std::shared_ptr<CDownloading> m_downloading;

   public:
    YahooSession(const StrList& symbolsList, bool ignoreErrorSymbols) : m_server(refuse) {
      SetEnvironmentVariable(L"YLOADER_TEST_SERVER", m_server.address().c_str());

      auto symbols = std::make_shared<StrList>(symbolsList);
      m_downloading = std::make_shared<CDownloading>(makeParams((unsigned int)symbols->size(), ignoreErrorSymbols), &m_errorSymbols,
        symbols, std::make_shared<yloader::UniqueSymbolsSet>(), std::make_shared<SymbolsListIterator>(symbols.get()),
        std::make_shared<YahooEventDelegator>());
      m_downloading->start();
    }

    ~YahooSession() {
      m_downloading.reset();
      SetEnvironmentVariable(L"YLOADER_TEST_SERVER", nullptr);
    }

    const TestServer& server() const { return m_server; }
    void cancel() { m_downloading->cancel(); }

    // waits for the end of the session, returns the symbols for the error
    // symbols file, separated by spaces
    std::wstring errorSymbols() {
      Assert::IsTrue(waitUntil([&] { return !m_downloading->isRunning(); }), L"still running");
      std::wstring result;
      for (const auto& symbol : m_errorSymbols) {
        result += (result.empty() ? L"" : L" ") + symbol;
      }
      return result;
    }
  };
#endif
}

namespace tests {
TEST_CLASS(DownloadingTests) {
 public:
  TEST_METHOD(DestroyingASessionWaitsForItsConnections) {
    Session session(20, 5);
    Assert::IsTrue(waitUntil([&] { return session.sink().started() == 5; }));

    session.destroy();
    Assert::AreEqual(5, session.sink().finished());

    // nothing is left running
    Sleep(2 * EVENT_DURATION);
    Assert::AreEqual(5, session.sink().started());
  }

  TEST_METHOD(DestroyingACanceledSessionWaitsForItsConnections) {
    Session session(20, 5);
    Assert::IsTrue(waitUntil([&] { return session.sink().started() == 5; }));

    session.cancel();
    session.destroy();
    Assert::AreEqual(5, session.sink().finished());
  }

  TEST_METHOD(DestroyingASessionThatJustStartedStopsIt) {
    Session session(20, 1);
    session.destroy();
    const int events = session.sink().finished();
    Assert::IsTrue(events <= 1);

    // nothing is left running
    Sleep(2 * EVENT_DURATION);
    Assert::AreEqual(events, session.sink().started());
  }

  TEST_METHOD(WritesTheErrorSymbolsFile) {
    const std::wstring file = tempFolder() + L"yloader_test_errors.txt";
    WriteFileSymbolsList symbols(file);
    symbols.add(L"MSFT");
    symbols.add(L"IBM");
    Assert::IsTrue(symbols.write());

    std::wstring first, second;
    std::wifstream(file) >> first >> second;
    DeleteFile(file.c_str());
    Assert::AreEqual(L"ibm"s, first);
    Assert::AreEqual(L"msft"s, second);
  }

  TEST_METHOD(ErrorSymbolsFileInAMissingFolderIsNotWritten) {
    WriteFileSymbolsList symbols(tempFolder() + L"yloader_missing_folder\\errors.txt");
    symbols.add(L"MSFT");
    Assert::IsFalse(symbols.write());
    Assert::IsFalse(symbols.write(true));
  }

  TEST_METHOD(SessionGoesThroughAllTheSymbols) {
    Session session(4, 2);
    Assert::IsTrue(waitUntil([&] { return !session.isRunning(); }));
    session.destroy();
    Assert::AreEqual(4, session.sink().finished());
  }

#ifdef _DEBUG
  // they would be skipped next time
  TEST_METHOD(RefusedSymbolsAreNotErrorSymbols) {
    YahooSession session({L"ERR401", L"ERR429", L"NODATA"}, true);
    Assert::AreEqual(L"nodata"s, session.errorSymbols());
  }

  TEST_METHOD(SymbolsWithALostConnectionAreNotErrorSymbols) {
    YahooSession session({L"DROPPED", L"CUTOFF", L"NODATA"}, true);
    Assert::AreEqual(L"nodata"s, session.errorSymbols());
  }

  TEST_METHOD(SymbolsWithAServerErrorOrUnreadableDataAreNotErrorSymbols) {
    YahooSession session({L"ERR500", L"UNREADABLE", L"NODATA"}, true);
    Assert::AreEqual(L"nodata"s, session.errorSymbols());
  }

  TEST_METHOD(CanceledSymbolsAreNotErrorSymbols) {
    YahooSession session({L"ERR401"}, true);
    Assert::IsTrue(waitUntil([&] { return session.server().count() > 0; }));
    // it's waiting to try again
    session.cancel();
    Assert::AreEqual(L""s, session.errorSymbols());
    Assert::IsTrue(session.server().count() < 5, L"not canceled");
  }

  TEST_METHOD(AllFailedSymbolsAreErrorSymbolsIfNotIgnored) {
    YahooSession session({L"ERR401", L"DROPPED", L"UNREADABLE", L"NODATA"}, false);
    Assert::AreEqual(L"dropped err401 nodata unreadable"s, session.errorSymbols());
  }
#endif
};
}
