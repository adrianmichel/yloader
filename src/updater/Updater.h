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

#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <httprequest.h>
#include <misc.h>
#include <thread.h>

/*
The update file, at https://www.yloader.com/updates.json, lists the versions
that YLoader can offer, in any order:

{
  "versions": [
    {
      "version": "6.2 Beta 1",
      "release_date": "2027-01-31T12:00:00",
      "description": "Shown in the update window.",
      "update_url": "https://www.yloader.com/dload/"
    },
    { "version": "6.1", ... }
  ]
}

Only "version" is required. It's written the way users see it, see Version in
misc.h, and it also says if it's a beta or a release candidate, like "6.2 RC 1".

When the newest version is a beta or a release candidate, the newest stable
version must be in the list too, for those who don't want betas. Older ones
should be left out, or somebody who skips the newest version is offered the one
before it.

The file can change later without breaking the versions that are already out:
fields that YLoader doesn't know are ignored, and so are entries with a version
that it can't read, for example of a new type. The others are still offered.

Versions up to 6.0.0.12 read http://www.yloader.com/update instead, which has
only one version, written as its Windows number, see VERSIONING.md.
*/

class VersionInfo {
 private:
  yloader::Version m_version;
  std::shared_ptr<yloader::DateTime> m_releaseDate;
  std::wstring m_description;
  std::wstring m_downloadUrl;

 public:
  // releaseDate can be null
  VersionInfo(const yloader::Version& version, std::shared_ptr<yloader::DateTime> releaseDate, const std::wstring& description,
              const std::wstring& downloadUrl);

  static std::shared_ptr<yloader::DateTime> getCurrentBuildInfo();

  const yloader::Version& getVersion() const { return m_version; }
  // null if not known
  std::shared_ptr<yloader::DateTime> getReleaseDate() const { return m_releaseDate; }
  // can be empty
  const std::wstring& getDescription() const { return m_description; }
  // never empty
  const std::wstring& getDownloadUrl() const { return m_downloadUrl; }
};

// The versions that the user doesn't want to hear about at startup. Each one is
// skipped by itself, older and newer versions are still offered. Only stable
// versions can be skipped: betas and release candidates are all turned on or off
// by one setting.
class SkippedVersions {
 private:
  std::set<std::wstring> m_versions;

 public:
  SkippedVersions() {}
  // from the text returned by toString, ignores what is not a version
  explicit SkippedVersions(const std::wstring& versions);

  bool contains(const yloader::Version& version) const;
  // does nothing for a beta or a release candidate
  void set(const yloader::Version& version, bool skip);

  std::wstring toString() const;
};

class AvailableVersions {
 private:
  std::vector<VersionInfo> m_versions;

 public:
  // From the content of the update file. Leaves out the entries without a valid
  // version, throws std::exception if none is left or if the content is
  // something else.
  explicit AvailableVersions(const std::string& content);

  // the newest version to offer to somebody who has the current one, null if
  // there is none. Release candidates count as betas.
  const VersionInfo* newest(const yloader::Version& current, bool includeBetas,
                            const SkippedVersions& skipped = SkippedVersions()) const;
};

// Called by the thread of the updater
class UpdaterHandler {
 public:
  virtual ~UpdaterHandler() {}

  virtual void checkingForUpdate() = 0;
  // the available versions are known
  virtual void updateChecked() = 0;
  virtual void updateError(const std::wstring& error) = 0;
};

// No proxy server if the address is empty
struct ProxySettings {
  std::wstring address;
  std::wstring userName;
  std::wstring password;
};

class Updater : public yloader::Thread {
 private:
  // m_mutex is for these two
  std::shared_ptr<const AvailableVersions> m_versions;
  ProxySettings m_proxy;
  mutable std::mutex m_mutex;
  UpdaterHandler& m_handler;
  std::wstring m_updateHostName;
  std::wstring m_updateDirectory;

  // for the members below, and locked while calling the handler
  std::mutex m_stopMutex;
  bool m_stopped = false;
  CurlHTTPRequest* m_request = nullptr;  // null if there is none

  ProxySettings getProxy() const {
    std::scoped_lock lock(m_mutex);
    return m_proxy;
  }
  std::string download();
  void setRequest(CurlHTTPRequest* request);
  // calls the handler, unless stopped
  template<typename F> void notify(F call) {
    std::scoped_lock lock(m_stopMutex);
    if (!m_stopped) {
      call(m_handler);
    }
  }

 public:
  // uses https, unless the host name starts with http://
  Updater(UpdaterHandler& handler, const std::wstring& lang, const StringSettable& hostName, const StringSettable& updateDirectory);
  // stops, and waits for the thread to end
  virtual ~Updater();

  // Cancels the check, and doesn't wait for its thread to end, which can take
  // about a second, or longer if it's still connecting. The handler is not
  // called anymore after this returns, so it must be called before the handler
  // is destroyed.
  void stop();

  // null until a check succeeds
  std::shared_ptr<const AvailableVersions> getVersions() const {
    std::scoped_lock lock(m_mutex);
    return m_versions;
  }

  // for the checks that start after this
  void setProxy(const ProxySettings& proxy) {
    std::scoped_lock lock(m_mutex);
    m_proxy = proxy;
  }

  void run(ThreadContext* context) override;
};
