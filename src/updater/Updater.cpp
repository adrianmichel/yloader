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

#include "stdafx.h"
#include "Updater.h"

using json = nlohmann::json;
using namespace yloader;
using namespace std;

constexpr auto VERSIONS = "versions";
constexpr auto VERSION = "version";
constexpr auto DESCRIPTION = "description";
constexpr auto RELEASE_DATE = "release_date";
constexpr auto DOWNLOAD_URL = "update_url";

constexpr auto DEFAULT_DOWNLOAD_URL = YLOADER_URL L"/dload/";

constexpr auto SKIPPED_VERSIONS_SEPARATOR = L";";

namespace {
  // empty if it's missing or not a text
  std::wstring getText(const json& object, const char* name) {
    const auto i = object.find(name);
    return i != object.end() && i->is_string() ? s2ws(i->get<std::string>()) : std::wstring();
  }

  std::shared_ptr<DateTime> getDate(const json& object) {
    const std::wstring date = getText(object, RELEASE_DATE);
    if (date.empty()) {
      return nullptr;
    }
    try {
      return std::make_shared<DateTime>(date);
    }
    catch (...) {
      LOG(log_error, L"Wrong release date: ", date);
      return nullptr;
    }
  }

  // Windows opens the link, so only a web page is accepted
  std::wstring getDownloadUrl(const json& object) {
    const std::wstring url = getText(object, DOWNLOAD_URL);
    return boost::istarts_with(url, L"https://") || boost::istarts_with(url, L"http://") ? url : DEFAULT_DOWNLOAD_URL;
  }

  // nothing if the text is not a version
  std::optional<Version> getVersion(const std::wstring& version) {
    try {
      return Version(version);
    }
    catch (const VersionException& e) {
      LOG(log_error, L"Wrong version: ", e.message());
      return std::nullopt;
    }
  }
}

VersionInfo::VersionInfo(const Version& version, std::shared_ptr<DateTime> releaseDate, const std::wstring& description,
                         const std::wstring& downloadUrl)
    : m_version(version), m_releaseDate(releaseDate), m_description(description), m_downloadUrl(downloadUrl) {}

shared_ptr<yloader::DateTime> VersionInfo::getCurrentBuildInfo() {
  const IMAGE_NT_HEADERS* nt_header = (const IMAGE_NT_HEADERS*)((char*)&__ImageBase + __ImageBase.e_lfanew);

  return std::make_shared< yloader::DateTime >(nt_header->FileHeader.TimeDateStamp);
}

SkippedVersions::SkippedVersions(const std::wstring& versions) {
  std::vector<std::wstring> parts;
  boost::split(parts, versions, boost::is_any_of(SKIPPED_VERSIONS_SEPARATOR));
  for (const auto& part : parts) {
    const auto version = ::getVersion(boost::trim_copy(part));
    if (version) {
      set(*version, true);
    }
  }
}

bool SkippedVersions::contains(const Version& version) const {
  return m_versions.count(version.toString()) != 0;
}

void SkippedVersions::set(const Version& version, bool skip) {
  if (!version.isStable()) {
    return;
  }
  if (skip) {
    m_versions.insert(version.toString());
  }
  else {
    m_versions.erase(version.toString());
  }
}

std::wstring SkippedVersions::toString() const {
  return boost::join(m_versions, SKIPPED_VERSIONS_SEPARATOR);
}

AvailableVersions::AvailableVersions(const std::string& content) {
  const json root = json::parse(content, nullptr, false);
  if (!root.is_object() || !root.contains(VERSIONS) || !root[VERSIONS].is_array()) {
    throw std::runtime_error("The answer from the YLoader website is not a list of versions");
  }

  for (const json& entry : root[VERSIONS]) {
    if (entry.is_object()) {
      const auto version = ::getVersion(getText(entry, VERSION));
      if (version) {
        m_versions.push_back(VersionInfo(*version, getDate(entry), getText(entry, DESCRIPTION), ::getDownloadUrl(entry)));
      }
    }
  }

  // not the same as having the latest version
  if (m_versions.empty()) {
    throw std::runtime_error("The YLoader website has no version that this YLoader can read");
  }
}

const VersionInfo* AvailableVersions::newest(const Version& current, bool includeBetas, const SkippedVersions& skipped) const {
  const VersionInfo* newest = nullptr;
  for (const auto& version : m_versions) {
    if ((includeBetas || version.getVersion().isStable()) && !skipped.contains(version.getVersion()) &&
        version.getVersion() > (newest ? newest->getVersion() : current)) {
      newest = &version;
    }
  }
  return newest;
}

constexpr auto DEFAULT_YLOADER_UPDATE_HOST_NAME = L"www.yloader.com";
constexpr auto DEFAULT_YLOADER_UPDATE_DIRECTORY = L"/updates.json";
constexpr auto HTTP_PREFIX = L"http://";
constexpr auto USER_AGENT = L"YLoader";
constexpr unsigned int UPDATE_TIMEOUT = 30;  // seconds

Updater::Updater(UpdaterHandler& handler, const std::wstring& lang, const StringSettable& hostName, const StringSettable& updateDirectory)
    : Thread(L"Updater thread"),
      m_handler(handler),
      m_updateHostName(hostName.getValue(DEFAULT_YLOADER_UPDATE_HOST_NAME)),
      m_updateDirectory(updateDirectory.getValue(DEFAULT_YLOADER_UPDATE_DIRECTORY)) {}

constexpr auto UNKNOWN_ERROR = L"Unknown error";

void Updater::setRequest(CurlHTTPRequest* request) {
  std::scoped_lock lock(m_stopMutex);
  m_request = request;
  if (request && m_stopped) {
    request->cancel();
  }
}

void Updater::stop() {
  std::scoped_lock lock(m_stopMutex);
  m_stopped = true;
  if (m_request) {
    m_request->cancel();
  }
}

std::string Updater::download() {
  const bool http = boost::istarts_with(m_updateHostName, HTTP_PREFIX);
  const std::wstring hostName = http ? m_updateHostName.substr(std::wcslen(HTTP_PREFIX)) : m_updateHostName;

  CurlHTTPRequest request(hostName, http, true, true);
  request.setFollowRedirects(true);

  setRequest(&request);
  const std::shared_ptr<void> clearRequest(nullptr, [this](void*) { setRequest(nullptr); });

  const ProxySettings proxy = getProxy();
  const auto content = request.get(m_updateDirectory + L"?" + getVersionQueryArgs(), L"", USER_AGENT,
    proxy.address, proxy.userName, proxy.password, UPDATE_TIMEOUT);
  return content ? *content : std::string();
}

void Updater::run(yloader::ThreadBase::ThreadContext* context) {
  try {
    notify([](UpdaterHandler& handler) { handler.checkingForUpdate(); });

    const auto versions = std::make_shared<const AvailableVersions>(download());

    {
      std::scoped_lock lock(m_mutex);
      m_versions = versions;
    }

    notify([](UpdaterHandler& handler) { handler.updateChecked(); });
  }
  catch (const InternetException& e) {
    notify([&](UpdaterHandler& handler) { handler.updateError(e.message()); });
  }
  catch (const std::exception& e) {
    notify([&](UpdaterHandler& handler) { handler.updateError(yloader::s2ws(e.what())); });
  }
  catch (...) {
    notify([](UpdaterHandler& handler) { handler.updateError(UNKNOWN_ERROR); });
  }
}

Updater::~Updater() {
  stop();
  if (handle()) {
    waitForThread();
  }
}
