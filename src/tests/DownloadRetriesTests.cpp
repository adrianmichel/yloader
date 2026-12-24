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

// Tests for what happens after a failed download (DownloadRetries). Nothing is
// downloaded, the tests make up the results.

#include "pch.h"

#include <barrier>
#include <future>
#include <thread>
#include <vector>

#include "../yahooplugin/downloadretries.h"

#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::chrono_literals;

namespace {
  using enum AttemptResult;

  constexpr int RETRIES = 4;

  // Gives the results in order, then repeats the last one
  class Attempts {
   private:
    const std::vector<AttemptResult> m_results;
    size_t m_count = 0;

   public:
    Attempts(const std::vector<AttemptResult>& results) : m_results(results) {}

    AttemptResult next() {
      const size_t index = m_count < m_results.size() ? m_count : m_results.size() - 1;
      ++m_count;
      return m_results[index];
    }

    size_t count() const { return m_count; }
  };

  void check(DownloadRetries& retries, const std::vector<AttemptResult>& results, AttemptResult expected, size_t expectedCount) {
    Attempts attempts(results);
    Assert::IsTrue(expected == retries.run([&] { return attempts.next(); }, RETRIES), L"result");
    Assert::AreEqual(expectedCount, attempts.count(), L"attempts");
  }
}

namespace tests
{
  TEST_CLASS(DownloadRetriesTests)
  {
  public:

    TEST_METHOD(SuccessIsNotRetried) {
      DownloadRetries retries(1ms, {}, {});
      check(retries, {ok}, ok, 1);
    }

    TEST_METHOD(NoDataIsNotRetried) {
      DownloadRetries retries(1ms, {}, {});
      check(retries, {no_data}, no_data, 1);
    }

    TEST_METHOD(CanceledIsNotRetried) {
      DownloadRetries retries(1ms, {}, {});
      check(retries, {canceled}, canceled, 1);
    }

    TEST_METHOD(ProxyErrorsAreNotRetried) {
      DownloadRetries retries(1ms, {}, {});
      check(retries, {proxy_error}, proxy_error, 1);
    }

    TEST_METHOD(ErrorsAreRetried) {
      DownloadRetries retries(1ms, {}, {});
      for (AttemptResult error : {unauthorized, too_many_requests, other_error}) {
        check(retries, {error}, error, 1 + RETRIES);
        check(retries, {error, error, ok}, ok, 3);
      }
    }

    TEST_METHOD(CancelEndsTheWait) {
      DownloadRetries retries(1h, {}, {});
      std::promise<void> attempted;
      auto download = std::async(std::launch::async, [&] {
        return retries.run([&] { attempted.set_value(); return other_error; }, RETRIES);
      });

      attempted.get_future().wait();
      retries.cancel();
      Assert::IsTrue(std::future_status::ready == download.wait_for(10s), L"still waiting");
      Assert::IsTrue(canceled == download.get());
    }

    // canceling a session doesn't affect the next one
    TEST_METHOD(DownloadsWorkAfterCancel) {
      DownloadRetries retries(1ms, {}, {});
      retries.cancel();
      check(retries, {other_error, ok}, ok, 2);
    }

    // 429: one pause before each new attempt, longer each time
    TEST_METHOD(TooManyRequestsWaitsLongerEachTime) {
      DownloadRetries retries(1h, {50ms, 100ms}, {});
      retries.setWaitWhenRefused(true);
      const auto start = DownloadRetries::Clock::now();
      check(retries, {too_many_requests, too_many_requests, ok}, ok, 3);
      Assert::IsTrue(DownloadRetries::Clock::now() - start >= 150ms, L"too fast");
    }

    // after the longest pause, the next symbols don't wait anymore, until a
    // request is answered
    TEST_METHOD(TooManyRequestsGivesUp) {
      DownloadRetries retries(1h, {1ms, 1ms}, {});
      retries.setWaitWhenRefused(true);
      check(retries, {too_many_requests}, too_many_requests, 3);
      check(retries, {too_many_requests}, too_many_requests, 1);
      check(retries, {no_data}, no_data, 1);
      check(retries, {too_many_requests, ok}, ok, 2);
    }

    TEST_METHOD(NewSessionForgetsThePauses) {
      DownloadRetries retries(1h, {1ms, 1ms}, {});
      retries.setWaitWhenRefused(true);
      check(retries, {too_many_requests}, too_many_requests, 3);
      retries.setWaitWhenRefused(true);
      check(retries, {too_many_requests}, too_many_requests, 3);
    }

    // a pause started by one connection holds the others too
    TEST_METHOD(PauseIsShared) {
      DownloadRetries retries(1h, {1h}, {});
      retries.setWaitWhenRefused(true);
      std::promise<void> refused;
      auto download = std::async(std::launch::async, [&] {
        return retries.run([&] { refused.set_value(); return too_many_requests; }, RETRIES);
      });
      refused.get_future().wait();
      // time for the pause to start
      std::this_thread::sleep_for(100ms);

      Attempts other({ok});
      auto otherDownload = std::async(std::launch::async, [&] {
        return retries.run([&] { return other.next(); }, RETRIES);
      });
      Assert::IsTrue(std::future_status::timeout == otherDownload.wait_for(100ms), L"didn't wait");

      retries.cancel();
      Assert::IsTrue(canceled == otherDownload.get());
      Assert::IsTrue(canceled == download.get());
      Assert::AreEqual(size_t(0), other.count());
    }

    // several connections refused at the same time make a single pause, so the
    // second pause is still available
    TEST_METHOD(RequestsSentBeforeThePauseDontMakeItLonger) {
      DownloadRetries retries(1h, {200ms, 1h}, {});
      retries.setWaitWhenRefused(true);
      std::barrier together(2);
      auto run = [&] {
        bool first = true;
        return retries.run([&] {
          if (first) {
            first = false;
            together.arrive_and_wait();
            return too_many_requests;
          }
          return ok;
        }, RETRIES);
      };
      auto download1 = std::async(std::launch::async, run);
      auto download2 = std::async(std::launch::async, run);
      const bool ready1 = download1.wait_for(10s) == std::future_status::ready;
      const bool ready2 = download2.wait_for(10s) == std::future_status::ready;
      retries.cancel();
      Assert::IsTrue(ready1 && ready2, L"waited for the second pause");
      Assert::IsTrue(ok == download1.get());
      Assert::IsTrue(ok == download2.get());
    }

    // 401: only a few longer waits
    TEST_METHOD(UnauthorizedWaitsLongerEachTime) {
      DownloadRetries retries(1h, {}, {50ms, 100ms});
      retries.setWaitWhenRefused(true);
      const auto start = DownloadRetries::Clock::now();
      check(retries, {unauthorized}, unauthorized, 3);
      Assert::IsTrue(DownloadRetries::Clock::now() - start >= 150ms, L"too fast");
      check(retries, {unauthorized, ok}, ok, 2);
    }

    TEST_METHOD(OtherErrorsAreRetriedTheSameWhenWaiting) {
      DownloadRetries retries(1ms, {1h}, {1h});
      retries.setWaitWhenRefused(true);
      check(retries, {other_error}, other_error, 1 + RETRIES);
    }

    // the longer waits are optional
    TEST_METHOD(DoesntWaitByDefault) {
      DownloadRetries retries(1ms, {1h}, {1h});
      check(retries, {too_many_requests}, too_many_requests, 1 + RETRIES);
      check(retries, {unauthorized}, unauthorized, 1 + RETRIES);
    }
  };
}
