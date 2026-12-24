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

#include <misc.h>
#include <thread.h>

/*
The update file, at https://www.yloader.com/updates.json, lists the versions
that YLoader can offer, in any order:

{
  "versions": [
    {
      "version": "6.1.9.1",
      "beta": true,
      "title": "6.2 Beta 1",
      "release_date": "2027-01-31T12:00:00",
      "description": "Shown in the update window.",
      "update_url": "https://www.yloader.com/dload/"
    },
    { "version": "6.1", ... }
  ]
}

Only "version" is required, and "beta" is false if it's missing. When the
newest version is a beta, the newest final version must be in the list too, for
those who don't want betas or skipped this one. Older ones should be left out,
or somebody who skips the newest version is offered the one before it.

The number of a beta must be between the version before it and the final version
that it leads to, so that those who have the beta are offered the final version.
For example, 6.1.9.1 and 6.1.9.2 are betas for 6.2, and "title" says so. Each
beta needs a higher number than the one before.

Versions up to 6.0.0.12 read http://www.yloader.com/update instead, which has
another format and can't have betas.
*/

class VersionInfo {
 private:
  yloader::Version m_version;
  bool m_beta;
  std::wstring m_title;
  std::shared_ptr<yloader::DateTime> m_releaseDate;
  std::wstring m_description;
  std::wstring m_downloadUrl;

 public:
  // releaseDate can be null
  VersionInfo(const yloader::Version& version, bool beta, const std::wstring& title,
              std::shared_ptr<yloader::DateTime> releaseDate, const std::wstring& description, const std::wstring& downloadUrl);

  static std::shared_ptr<yloader::DateTime> getCurrentBuildInfo();

  const yloader::Version& getVersion() const { return m_version; }
  bool isBeta() const { return m_beta; }
  // null if not known
  std::shared_ptr<yloader::DateTime> getReleaseDate() const { return m_releaseDate; }
  // can be empty
  const std::wstring& getDescription() const { return m_description; }
  // never empty
  const std::wstring& getDownloadUrl() const { return m_downloadUrl; }

  // the version number, after the title if there is one, for example
  // "6.2 Beta 1 (6.1.9.1)". It always says if it's a beta.
  std::wstring getName() const;
};

// The versions that the user doesn't want to hear about at startup. Each one is
// skipped by itself, older and newer versions are still offered.
class SkippedVersions {
 private:
  std::set<std::wstring> m_versions;

 public:
  SkippedVersions() {}
  // from the text returned by toString, ignores what is not a version
  explicit SkippedVersions(const std::wstring& versions);

  bool contains(const yloader::Version& version) const;
  void set(const yloader::Version& version, bool skip);

  std::wstring toString() const;
};

class AvailableVersions {
 private:
  std::vector<VersionInfo> m_versions;

 public:
  // From the content of the update file. Leaves out the entries without a valid
  // version, throws std::exception if the content is something else.
  explicit AvailableVersions(const std::string& content);

  // the newest version to offer to somebody who has the current one, null if
  // there is none
  const VersionInfo* newest(const yloader::Version& current, bool includeBetas,
                            const SkippedVersions& skipped = SkippedVersions()) const;
};

class UpdaterHandler {
 public:
  virtual ~UpdaterHandler() {}

  virtual void checkingForUpdate() = 0;
  // the available versions are known
  virtual void updateChecked() = 0;
  virtual void updateError(const std::wstring& error) = 0;
};

class Updater : public yloader::Thread {
 private:
  std::shared_ptr<const AvailableVersions> m_versions;
  mutable std::mutex m_mutex;
  UpdaterHandler& m_handler;
  std::wstring m_updateHostName;
  std::wstring m_updateDirectory;

  std::string download() const;

 public:
  // uses https, unless the host name starts with http://
  Updater(UpdaterHandler& handler, const std::wstring& lang, const StringSettable& hostName, const StringSettable& updateDirectory);
  virtual ~Updater();

  // null until a check succeeds
  std::shared_ptr<const AvailableVersions> getVersions() const {
    std::scoped_lock lock(m_mutex);
    return m_versions;
  }

  void run(ThreadContext* context) override;
};
