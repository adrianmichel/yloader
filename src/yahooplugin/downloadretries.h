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

#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>

enum class AttemptResult {
  ok,
  no_data,            // 404
  unauthorized,       // 401
  too_many_requests,  // 429
  canceled,
  other_error
};

// Decides if and when to try again after a failed download. One object is
// shared by all the connections.
class DownloadRetries {
 public:
  using Clock = std::chrono::steady_clock;

 private:
  const Clock::duration m_retryWait;

  mutable std::mutex m_mx;
  std::condition_variable m_canceled;
  unsigned int m_cancelCount = 0;

  unsigned int cancelCount() const {
    std::scoped_lock lock(m_mx);
    return m_cancelCount;
  }

  // returns false if canceled since cancelCount was read
  bool wait(Clock::duration duration, unsigned int cancelCount) {
    std::unique_lock lock(m_mx);
    return !m_canceled.wait_for(lock, duration, [&] { return m_cancelCount != cancelCount; });
  }

 public:
  explicit DownloadRetries(Clock::duration retryWait) : m_retryWait(retryWait) {}

  // ends the waits of all the downloads in progress, which then stop
  void cancel() {
    {
      std::scoped_lock lock(m_mx);
      ++m_cancelCount;
    }
    m_canceled.notify_all();
  }

  // Calls attempt until there is no point in trying again, and returns the
  // last result
  AttemptResult run(const std::function<AttemptResult()>& attempt, int retries) {
    const unsigned int cancelCount = this->cancelCount();

    while (true) {
      const AttemptResult result = attempt();

      if (result == AttemptResult::ok || result == AttemptResult::no_data || result == AttemptResult::canceled) {
        return result;
      }

      if (retries-- <= 0) {
        return result;
      }

      if (!wait(m_retryWait, cancelCount)) {
        return AttemptResult::canceled;
      }
    }
  }
};
