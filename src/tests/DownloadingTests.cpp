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

// headers that yahoodata.h expects to be already included
#include <afxwin.h>
#include <afxdisp.h>
#include <boost/algorithm/string.hpp>
#include <nlohmann/json.hpp>
#include <atomic>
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

#include <downloading.h>

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {
#ifdef _DEBUG
  constexpr const wchar_t* YAHOO_PLUGIN_FILE = L"yahood.ypi";
#else
  constexpr const wchar_t* YAHOO_PLUGIN_FILE = L"yahooplugin.ypi";
#endif

  constexpr DWORD EVENT_DURATION = 300;  // ms
  constexpr ULONGLONG TIMEOUT = 5000;    // ms

  // the plugin is built in the same folder as the tests dll
  YDataSourcePluginPtr yahooPlugin() {
    HMODULE module = 0;
    GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
      reinterpret_cast<LPCTSTR>(&yahooPlugin), &module);
    wchar_t path[MAX_PATH] = {};
    GetModuleFileName(module, path, MAX_PATH);
    const std::wstring dll(path);
    return std::make_shared<YDataSourcePlugin>(dll.substr(0, dll.find_last_of(L'\\') + 1) + YAHOO_PLUGIN_FILE);
  }

  DataParams makeParams(unsigned int connections) {
    return DataParams(L"", false, false, L"", yahooPlugin(), L"", daily, true, true, false,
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

  TEST_METHOD(SessionGoesThroughAllTheSymbols) {
    Session session(4, 2);
    Assert::IsTrue(waitUntil([&] { return !session.isRunning(); }));
    session.destroy();
    Assert::AreEqual(4, session.sink().finished());
  }
};
}
