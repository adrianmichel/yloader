/*
Copyright(C) 2020  YLoader.com

This program is free software : you can redistribute it and / or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.If not, see <http://www.gnu.org/licenses/>.
*/

#define STR_EXPAND(tok) #tok
#define STR(tok) STR_EXPAND(tok)

// The last part of the Windows version number is 0 to 49 for a beta, 50 to 99
// for a release candidate, and 100 for a stable version. It's never typed, see
// FILEVER. What the versions mean is explained in doc/versionnumbers.htm, and
// how to make a new one in VERSIONING.md.
#define VERSION_BETA 0
#define VERSION_RC 50
#define VERSION_STABLE 100

// The version of YLoader. Everything else comes from these 5 lines.
#define VERSION_MAJOR 6
#define VERSION_MINOR 1
#define VERSION_PATCH 0
#define VERSION_TYPE VERSION_STABLE
// 1 for Beta 1 or RC 1, 0 for a stable version
#define VERSION_TYPE_NUMBER 0

// The name shown to users: "6.1", "6.1.1", "6.2 Beta 1" or "6.2 RC 1"
#if VERSION_PATCH == 0
#define VERSION_NUMBERS STR(VERSION_MAJOR) "." STR(VERSION_MINOR)
#else
#define VERSION_NUMBERS STR(VERSION_MAJOR) "." STR(VERSION_MINOR) "." STR(VERSION_PATCH)
#endif
#if VERSION_TYPE == VERSION_BETA
#define VERSION_NAME VERSION_NUMBERS " Beta " STR(VERSION_TYPE_NUMBER)
#elif VERSION_TYPE == VERSION_RC
#define VERSION_NAME VERSION_NUMBERS " RC " STR(VERSION_TYPE_NUMBER)
#else
#define VERSION_NAME VERSION_NUMBERS
#endif
#define WVERSION_NAME _T(VERSION_NAME)

// The version number for Windows, which needs 4 numbers. It's lower for a beta
// than for a release candidate, and highest for the stable version.
#define FILEVER VERSION_MAJOR,VERSION_MINOR,VERSION_PATCH,VERSION_TYPE + VERSION_TYPE_NUMBER

#define STRCOMPANYNAME "YLoader"
#define STRPRODUCTNAME STRCOMPANYNAME
#define COPYRIGHT_YEARS "2008-2027"
#define STRCOPYRIGHT "Copyright © " COPYRIGHT_YEARS " YLoader.com"
#define WSTRCOPYRIGHT L"Copyright \u00A9 " COPYRIGHT_YEARS " YLoader.com"
#define STRPRODUCT_DESC "Historical Quotes Downloader"
#define STRPRODUCT_NAME _T(STRCOMPANYNAME)
#define YLOADER_URL L"https://www.yloader.com"
#define LANG L"en_us"
