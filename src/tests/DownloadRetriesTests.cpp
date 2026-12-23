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

#include <future>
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
      DownloadRetries retries(1ms);
      check(retries, {ok}, ok, 1);
    }

    TEST_METHOD(NoDataIsNotRetried) {
      DownloadRetries retries(1ms);
      check(retries, {no_data}, no_data, 1);
    }

    TEST_METHOD(CanceledIsNotRetried) {
      DownloadRetries retries(1ms);
      check(retries, {canceled}, canceled, 1);
    }

    TEST_METHOD(ErrorsAreRetried) {
      DownloadRetries retries(1ms);
      for (AttemptResult error : {unauthorized, too_many_requests, other_error}) {
        check(retries, {error}, error, 1 + RETRIES);
        check(retries, {error, error, ok}, ok, 3);
      }
    }

    TEST_METHOD(CancelEndsTheWait) {
      DownloadRetries retries(1h);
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
      DownloadRetries retries(1ms);
      retries.cancel();
      check(retries, {other_error, ok}, ok, 2);
    }
  };
}
