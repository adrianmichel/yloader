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
#include "yloader.h"
#include "UpdateDlg.h"
#include "afxdialogex.h"

// CUpdateDlg dialog

IMPLEMENT_DYNAMIC(CUpdateDlg, CDialogEx)

CUpdateDlg::CUpdateDlg(const VersionInfo& newVersion, bool checkAtStartup,
                       bool includeBetas, bool skip, CWnd* pParent /*=NULL*/)
    : CDialogEx(IDD_DIALOG_UPDATE, pParent),
      m_checkAtStartup(checkAtStartup ? TRUE : FALSE),
      m_includeBetas(includeBetas ? TRUE : FALSE),
      m_skip(skip ? TRUE : FALSE),
      m_newVersion(newVersion) {}

CUpdateDlg::~CUpdateDlg() {}

void CUpdateDlg::DoDataExchange(CDataExchange* pDX) {
  CDialogEx::DoDataExchange(pDX);
  DDX_Control(pDX, IDC_RICHEDIT2_UPDATE_DESCRIPTION, m_description);
  DDX_Check(pDX, IDC_CHECK_STARTUP, m_checkAtStartup);
  DDX_Check(pDX, IDC_CHECK_INCLUDE_BETAS, m_includeBetas);
  DDX_Check(pDX, IDC_CHECK_SKIP_VERSION, m_skip);
  DDX_Text(pDX, IDC_STATIC_CURRENT_VERSION_INFO, m_currentVersionInfo);
  DDX_Text(pDX, IDC_STATIC_NEW_VERSION_INFO, m_newVersionInfo);
  DDX_Control(pDX, IDC_STATIC_CURRENT_VERSION, m_labelCurrentVersion);
  DDX_Control(pDX, IDC_STATIC_NEW_VERSION, m_labelNewVersion);
  DDX_Control(pDX, IDC_STATIC_DESCRIPTION, m_labelDescription);
  DDX_Text(pDX, IDC_MFCLINK_UPDATE_LINK, m_updateUrl);
  DDX_Text(pDX, IDC_STATIC_BETA_NOTE, m_betaNote);
}

BEGIN_MESSAGE_MAP(CUpdateDlg, CDialogEx)
END_MESSAGE_MAP()

// Only a stable version can be skipped. The description gets the free space.
void CUpdateDlg::hideSkip() {
  CWnd* skip = GetDlgItem(IDC_CHECK_SKIP_VERSION);
  CWnd* link = GetDlgItem(IDC_MFCLINK_UPDATE_LINK);
  CRect skipRect, nextRect, linkRect, descriptionRect;
  skip->GetWindowRect(&skipRect);
  GetDlgItem(IDC_CHECK_INCLUDE_BETAS)->GetWindowRect(&nextRect);
  link->GetWindowRect(&linkRect);
  m_description.GetWindowRect(&descriptionRect);
  const int space = nextRect.top - skipRect.top;

  skip->ShowWindow(SW_HIDE);
  linkRect.OffsetRect(0, space);
  ScreenToClient(&linkRect);
  link->MoveWindow(&linkRect);
  descriptionRect.bottom += space;
  ScreenToClient(&descriptionRect);
  m_description.MoveWindow(&descriptionRect);
}

BOOL CUpdateDlg::OnInitDialog() {
  CDialogEx::OnInitDialog();

  switch (m_newVersion.getVersion().getType()) {
    case yloader::Version::Type::BETA:
      SetWindowText(L"New YLoader Beta Version Available!");
      m_betaNote = L"This is a beta, a test version that can still have problems.";
      break;
    case yloader::Version::Type::RC:
      SetWindowText(L"New YLoader Release Candidate Available!");
      m_betaNote = L"This is a release candidate, the last test before the release.";
      break;
  }

  if (!m_newVersion.getVersion().isStable()) {
    hideSkip();
  }

  m_description.SetWindowText(m_newVersion.getDescription().empty()
                                  ? L"No description available"
                                  : m_newVersion.getDescription().c_str());

  m_currentVersionInfo =
      (yloader::Version::CURRENT.toString() + L", built on " + VersionInfo::getCurrentBuildInfo()->to_simple_string()).c_str();

  m_newVersionInfo = (m_newVersion.getVersion().toString() +
      (m_newVersion.getReleaseDate() ? L", built on " + m_newVersion.getReleaseDate()->to_simple_string() : L"")).c_str();

  m_labelCurrentVersion.setBold();
  m_labelNewVersion.setBold();
  m_labelDescription.setBold();
  m_updateUrl = m_newVersion.getDownloadUrl().c_str();

  UpdateData(FALSE);

  return TRUE;  // return TRUE unless you set the focus to a control
                // EXCEPTION: OCX Property Pages should return FALSE
}
