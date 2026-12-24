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
#include <vector>

enum class AttemptResult {
  ok,
  no_data,            // 404
  unauthorized,       // 401
  too_many_requests,  // 429
  proxy_error,        // no connection to the proxy, or 407
  canceled,
  other_error
};

// Decides if and when to try again after a failed download. One object is
// shared by all the connections.
//
// Normally the errors are retried a few times after a short wait, except
// proxy_error, because the proxy settings are still wrong the next time. If set
// to wait when refused:
//  - too_many_requests pauses all the connections. The pauses get longer until
//    a request is answered. After the longest one, the downloads fail without
//    waiting, until a request is answered again.
//  - unauthorized makes only that download wait, longer each time.
class DownloadRetries {
 public:
  using Clock = std::chrono::steady_clock;

 private:
  const Clock::duration m_retryWait;
  const std::vector<Clock::duration> m_pauses;
  const std::vector<Clock::duration> m_unauthorizedWaits;

  mutable std::mutex m_mx;
  std::condition_variable m_canceled;
  unsigned int m_cancelCount = 0;
  bool m_waitWhenRefused = false;
  size_t m_pauseCount = 0;  // since the last answered request
  Clock::time_point m_pauseStart;
  Clock::time_point m_pauseEnd;

  unsigned int cancelCount() const {
    std::scoped_lock lock(m_mx);
    return m_cancelCount;
  }

  // returns false if canceled since cancelCount was read
  bool wait(Clock::duration duration, unsigned int cancelCount) {
    std::unique_lock lock(m_mx);
    return !m_canceled.wait_for(lock, duration, [&] { return m_cancelCount != cancelCount; });
  }

  // returns false if canceled since cancelCount was read
  bool waitForPauseEnd(unsigned int cancelCount) {
    std::unique_lock lock(m_mx);
    // another connection may start a new pause during the wait
    while (m_cancelCount == cancelCount && Clock::now() < m_pauseEnd) {
      const Clock::time_point pauseEnd = m_pauseEnd;
      m_canceled.wait_until(lock, pauseEnd);
    }
    return m_cancelCount == cancelCount;
  }

  // returns false if there were too many pauses already
  bool pause(Clock::time_point requestStart) {
    std::scoped_lock lock(m_mx);
    // the requests sent before the pause say nothing new
    if (requestStart >= m_pauseStart) {
      if (m_pauseCount >= m_pauses.size()) {
        return false;
      }
      m_pauseStart = Clock::now();
      m_pauseEnd = m_pauseStart + m_pauses[m_pauseCount++];
    }
    return true;
  }

  void answered(Clock::time_point requestStart) {
    std::scoped_lock lock(m_mx);
    if (requestStart >= m_pauseStart) {
      m_pauseCount = 0;
    }
  }

  bool waitWhenRefused() const {
    std::scoped_lock lock(m_mx);
    return m_waitWhenRefused;
  }

  // m_mx must be locked
  void reset(bool waitWhenRefused) {
    m_waitWhenRefused = waitWhenRefused;
    m_pauseCount = 0;
    m_pauseStart = m_pauseEnd = Clock::time_point();
  }

 public:
  DownloadRetries(Clock::duration retryWait, const std::vector<Clock::duration>& pauses,
                  const std::vector<Clock::duration>& unauthorizedWaits)
      : m_retryWait(retryWait), m_pauses(pauses), m_unauthorizedWaits(unauthorizedWaits) {}

  // call before each session, it also forgets the pauses of the last one
  void setWaitWhenRefused(bool wait) {
    std::scoped_lock lock(m_mx);
    reset(wait);
  }

  // ends the waits of all the downloads in progress, which then stop
  void cancel() {
    {
      std::scoped_lock lock(m_mx);
      ++m_cancelCount;
      // so that a download that is just starting doesn't wait
      reset(false);
    }
    m_canceled.notify_all();
  }

  // Calls attempt until there is no point in trying again, and returns the
  // last result
  AttemptResult run(const std::function<AttemptResult()>& attempt, int retries) {
    const unsigned int cancelCount = this->cancelCount();
    size_t pauses = 0;
    size_t unauthorizedWaits = 0;

    while (true) {
      if (!waitForPauseEnd(cancelCount)) {
        return AttemptResult::canceled;
      }

      const Clock::time_point start = Clock::now();
      const AttemptResult result = attempt();

      if (result == AttemptResult::ok || result == AttemptResult::no_data) {
        answered(start);
        return result;
      }

      if (result == AttemptResult::canceled || result == AttemptResult::proxy_error) {
        return result;
      }

      if (waitWhenRefused() && result == AttemptResult::too_many_requests) {
        if (pauses++ >= m_pauses.size() || !pause(start)) {
          return result;
        }
        continue;
      }

      if (waitWhenRefused() && result == AttemptResult::unauthorized) {
        if (unauthorizedWaits >= m_unauthorizedWaits.size()) {
          return result;
        }
        if (!wait(m_unauthorizedWaits[unauthorizedWaits++], cancelCount)) {
          return AttemptResult::canceled;
        }
        continue;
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
