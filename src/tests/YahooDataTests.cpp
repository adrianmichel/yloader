// Tests for the parsing of the Yahoo json data (PriceData::parseJson).
//
// All the data is made up in the tests, nothing is downloaded. The Yahoo
// plugin is loaded only because PriceData needs a data source, its getData is
// never called.

#include "pch.h"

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

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace {
  constexpr double TOLERANCE = 0.0001;

#ifdef _DEBUG
  constexpr const wchar_t* YAHOO_PLUGIN_FILE = L"yahood.ypi";
#else
  constexpr const wchar_t* YAHOO_PLUGIN_FILE = L"yahooplugin.ypi";
#endif

  // unix timestamps, 14:30 UTC
  constexpr const char* JAN_2 = "1704205800";
  constexpr const char* JAN_3 = "1704292200";
  constexpr const char* JAN_4 = "1704378600";

  // One bar as sent by Yahoo. The values are json text, so any of them can be
  // "null", which is what Yahoo sends for missing data.
  struct YahooBar {
    std::string timestamp;
    std::string open = "99";
    std::string high = "102";
    std::string low = "98";
    std::string close = "100";
    std::string adjclose = "100";
    std::string volume = "5000";
  };

  std::wstring makeJson(const std::vector<YahooBar>& bars) {
    auto array = [&bars](std::string YahooBar::* field) {
      std::string str;
      for (const auto& bar : bars) {
        str += (str.empty() ? "" : ",") + bar.*field;
      }
      return "[" + str + "]";
    };

    return yloader::s2ws(
      R"({"chart":{"result":[{"timestamp":)" + array(&YahooBar::timestamp) +
      R"(,"indicators":{"quote":[{"open":)" + array(&YahooBar::open) +
      R"(,"high":)" + array(&YahooBar::high) +
      R"(,"low":)" + array(&YahooBar::low) +
      R"(,"close":)" + array(&YahooBar::close) +
      R"(,"volume":)" + array(&YahooBar::volume) +
      R"(}],"adjclose":[{"adjclose":)" + array(&YahooBar::adjclose) +
      R"(}]}}],"error":null}})");
  }

  // the plugin is built in the same folder as the tests dll
  YDataSourcePluginPtr yahooPlugin() {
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

  // the settings that matter for parsing, everything else has default values
  struct Settings {
    bool adjust = true;
    bool validatePrices = true;
    // 0 - warning, 1 - error
    int invalidDataHandling = 0;
    bool skipMissingPrices = DEFAULT_SKIP_MISSING_PRICES;
  };

  DataParams makeParams(const Settings& settings) {
    return DataParams(L"", false, false, L"", yahooPlugin(), L"", daily, settings.adjust, true, false,
      COleDateTime(), COleDateTime(), settings.validatePrices, true, yloader::iso, false, 0, L"", L"", true,
      DEFAULT_SYMBOL_TIMEOUT, false, settings.invalidDataHandling, false, settings.skipMissingPrices, 1, DEFAULT_WAIT_WHEN_REFUSED, false, L"", CharactersMapping(),
      DEFAULT_FIELD_SEPARATOR, DEFAULT_VOLUME_MULTIPLIER, L"", L"-", L"", L"", DEFAULT_EXTENSION, false, L"", false,
      true, DEFAULT_FIXED_DECIMALS_COUNT, DEFAULT_DECIMAL_SEPARATOR);
  }

  // parses the bars the same way as if they came from Yahoo
  PriceDataPtr parse(const std::vector<YahooBar>& bars, const Settings& settings = {}) {
    // PriceData keeps a pointer to the range
    static const yloader::DateRange allDates;
    auto data = std::make_shared<PriceData>(L"TEST", allDates, 0, makeParams(settings));
    data->parseJson(makeJson(bars).c_str());
    return data;
  }

  void checkBar(const Bar& bar, double open, double high, double low, double close, __int64 volume) {
    Assert::AreEqual(open, bar.open(), TOLERANCE, L"open");
    Assert::AreEqual(high, bar.high(), TOLERANCE, L"high");
    Assert::AreEqual(low, bar.low(), TOLERANCE, L"low");
    Assert::AreEqual(close, bar.close(), TOLERANCE, L"close");
    Assert::AreEqual(volume, bar.volume(), L"volume");
  }

  void checkDate(const Bar& bar, const std::wstring& isoDate) {
    Assert::IsTrue(yloader::Date(isoDate, yloader::iso) == bar.date(), (L"date is not " + isoDate).c_str());
  }
}

namespace tests
{
  TEST_CLASS(YahooDataTests)
  {
  public:

    TEST_METHOD(GoodBarIsUnchanged) {
      for (bool adjust : {true, false}) {
        auto data = parse({{.timestamp = JAN_2}}, {.adjust = adjust});

        Assert::AreEqual(size_t(1), data->count());
        checkBar(*data->first(), 99, 102, 98, 100, 5000);
        checkDate(*data->first(), L"2024/01/02");
        Assert::IsFalse(data->hasInvalidBars());
      }
    }

    // adjusted close is half of the close: half the prices, twice the volume
    TEST_METHOD(PricesAreAdjusted) {
      auto data = parse({{.timestamp = JAN_2, .adjclose = "50"}}, {.adjust = true});

      Assert::AreEqual(size_t(1), data->count());
      checkBar(*data->first(), 49.5, 51, 49, 50, 10000);
    }

    TEST_METHOD(PricesAreNotAdjustedWhenAdjustIsOff) {
      auto data = parse({{.timestamp = JAN_2, .adjclose = "50"}}, {.adjust = false});

      Assert::AreEqual(size_t(1), data->count());
      checkBar(*data->first(), 99, 102, 98, 100, 5000);
    }

    // a bar with only the volume missing is kept, with volume 0
    TEST_METHOD(MissingVolumeIsZero) {
      auto data = parse({{.timestamp = JAN_2, .volume = "null"}});

      Assert::AreEqual(size_t(1), data->count());
      checkBar(*data->first(), 99, 102, 98, 100, 0);
    }

    // issues #25 and #26: only the adjusted close is missing, so the prices
    // and the volume must stay as they are
    TEST_METHOD(MissingAdjustedCloseKeepsPrices) {
      for (bool adjust : {true, false}) {
        auto data = parse({{.timestamp = JAN_2, .adjclose = "null"}}, {.adjust = adjust});

        Assert::AreEqual(size_t(1), data->count());
        checkBar(*data->first(), 99, 102, 98, 100, 5000);
        Assert::IsFalse(data->hasInvalidBars());
      }
    }

    TEST_METHOD(ZeroAdjustedCloseKeepsPrices) {
      for (bool adjust : {true, false}) {
        auto data = parse({{.timestamp = JAN_2, .adjclose = "0"}}, {.adjust = adjust});

        Assert::AreEqual(size_t(1), data->count());
        checkBar(*data->first(), 99, 102, 98, 100, 5000);
      }
    }

    // the other bars are still adjusted
    TEST_METHOD(MissingAdjustedCloseDoesNotAffectOtherBars) {
      auto data = parse({
        {.timestamp = JAN_2, .adjclose = "50"},
        {.timestamp = JAN_3, .adjclose = "null"},
        {.timestamp = JAN_4, .adjclose = "50"}});

      Assert::AreEqual(size_t(3), data->count());
      checkBar(*data->getBar(0), 49.5, 51, 49, 50, 10000);
      checkBar(*data->getBar(1), 99, 102, 98, 100, 5000);
      checkBar(*data->getBar(2), 49.5, 51, 49, 50, 10000);
    }

    // by default, the missing prices are saved as 0, and reported as invalid
    TEST_METHOD(MissingPricesAreZeroByDefault) {
      auto data = parse({
        {.timestamp = JAN_2},
        {.timestamp = JAN_3, .open = "null", .high = "null", .low = "null", .close = "null", .adjclose = "null", .volume = "null"},
        {.timestamp = JAN_4}});

      Assert::AreEqual(size_t(3), data->count());
      checkDate(*data->getBar(1), L"2024/01/03");
      checkBar(*data->getBar(1), 0, 0, 0, 0, 0);
      Assert::AreEqual(size_t(1), data->invalidBars().size());
    }

    // only the missing price is 0
    TEST_METHOD(OneMissingPriceIsZeroByDefault) {
      auto data = parse({{.timestamp = JAN_2, .open = "null"}});

      Assert::AreEqual(size_t(1), data->count());
      checkBar(*data->first(), 0, 102, 98, 100, 5000);
    }

    // if set to skip, a bar without prices is left out, and reported as invalid
    TEST_METHOD(BarWithMissingPricesIsSkipped) {
      auto data = parse({
        {.timestamp = JAN_2},
        {.timestamp = JAN_3, .open = "null", .high = "null", .low = "null", .close = "null", .adjclose = "null", .volume = "null"},
        {.timestamp = JAN_4}}, {.skipMissingPrices = true});

      Assert::AreEqual(size_t(2), data->count());
      checkDate(*data->getBar(0), L"2024/01/02");
      checkDate(*data->getBar(1), L"2024/01/04");
      Assert::AreEqual(size_t(1), data->invalidBars().size());
    }

    // any one of the prices is enough
    TEST_METHOD(BarWithOneMissingPriceIsSkipped) {
      const std::vector<YahooBar> bars = {
        {.timestamp = JAN_2, .open = "null"},
        {.timestamp = JAN_2, .high = "null"},
        {.timestamp = JAN_2, .low = "null"},
        {.timestamp = JAN_2, .close = "null"}};

      for (const auto& bar : bars) {
        Assert::IsTrue(parse({bar}, {.skipMissingPrices = true})->empty());
      }
    }

    TEST_METHOD(BarWithMissingPricesIsSkippedWithoutValidation) {
      auto data = parse({{.timestamp = JAN_2, .close = "null"}, {.timestamp = JAN_3}}, {.validatePrices = false, .skipMissingPrices = true});

      Assert::AreEqual(size_t(1), data->count());
      checkDate(*data->first(), L"2024/01/03");
      Assert::IsFalse(data->hasInvalidBars());
    }

    // invalid data set to be handled as an error still stops the symbol
    TEST_METHOD(MissingPricesAreAnErrorIfSetSo) {
      for (bool skip : {true, false}) {
        Assert::ExpectException<InvalidBarException>([skip] {
          parse({{.timestamp = JAN_2, .close = "null"}}, {.invalidDataHandling = 1, .skipMissingPrices = skip});
        });
      }
    }

    // in update mode, only the bars newer than the file are added to it
    TEST_METHOD(EraseUpToKeepsOnlyNewerBars) {
      auto data = parse({{.timestamp = JAN_2}, {.timestamp = JAN_3}, {.timestamp = JAN_4}});

      data->eraseUpTo(yloader::Date(2024, 1, 1));
      Assert::AreEqual(size_t(3), data->count());

      data->eraseUpTo(yloader::Date(2024, 1, 3));
      Assert::AreEqual(size_t(1), data->count());
      checkDate(*data->first(), L"2024/01/04");

      data->eraseUpTo(yloader::Date(2024, 1, 4));
      Assert::IsTrue(data->empty());
    }
  };
}
