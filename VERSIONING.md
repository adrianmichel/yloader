# Making a version of YLoader

What the versions mean, their order and the number that Windows uses are explained in the manual, under [Version numbers](src/doc/versionnumbers.htm) (online: https://www.yloader.com/doc/versionnumbers.html). This page is about making one.

## Where the version is set

Only in [src/include/versionno.h](src/include/versionno.h), in these lines:

```cpp
#define VERSION_MAJOR 6
#define VERSION_MINOR 1
#define VERSION_PATCH 0
#define VERSION_TYPE VERSION_STABLE
#define VERSION_TYPE_NUMBER 0
```

Everything else is calculated from them: the name that users see, the Windows number, the properties of the files, and the version of the setups. The build stops with an error if the lines don't make a valid version.

| To make | MAJOR | MINOR | PATCH | TYPE | TYPE_NUMBER |
| --- | --- | --- | --- | --- | --- |
| a beta, 6.2 Beta 1 | 6 | 2 | 0 | VERSION_BETA | 1 |
| the next beta, 6.2 Beta 2 | 6 | 2 | 0 | VERSION_BETA | 2 |
| a release candidate, 6.2 RC 1 | 6 | 2 | 0 | VERSION_RC | 1 |
| the stable version, 6.2 | 6 | 2 | 0 | VERSION_STABLE | 0 |
| a fix for it, 6.2.1 | 6 | 2 | 1 | VERSION_STABLE | 0 |
| builds between releases, 6.2 Beta 0 | 6 | 2 | 0 | VERSION_BETA | 0 |

After a release, change the version to Beta 0 of the next one, for example 6.2 Beta 0 after 6.1. This way a build made while working on 6.2 can't be mistaken for 6.1. Beta 0 is never published.

## Making a release

1. Change the lines above, and commit.
2. Build Release for x64 and for Win32. The setups are in `src\bin\installer`.
3. Write the entry for the update file, from `src\installer`:

   ```
   powershell -ExecutionPolicy Bypass -File updatefiles.ps1 -Exe ..\bin\Release\x64\yloader.exe -Date "2027-01-31 12:00" -DescriptionFile notice.txt
   ```

   `notice.txt` has the text shown in the update window. The window doesn't wrap it, so break the lines yourself: at most 10 lines, of about 75 characters.

   The script reads the version from `yloader.exe`. It writes `updates-entry.json`, and for 6.1 and its betas and release candidates also `update`. By default the link is the download page, `-Link` changes it.
4. Put the setups on the website first, then change the update files as described below. YLoader offers the new version as soon as they change.
5. Change the version to Beta 0 of the next release.

## The update files on the website

**updates.json** is read by YLoader 6.1 and later. It looks like this, and [Updater.h](src/updater/Updater.h) has the details:

```json
{
  "versions": [
    { "version": "6.2 Beta 1", "release_date": "...", "description": "...", "update_url": "..." },
    { "version": "6.1.1", "release_date": "...", "description": "...", "update_url": "..." }
  ]
}
```

- It has the newest stable version, and the newest beta or release candidate if that one is newer. Put the content of `updates-entry.json` in place of the entry that it replaces.
- When a stable version comes out, remove its betas and release candidates.
- The version says by itself if it's a beta, so there is no other field for that.

**update** (without an extension) is read by YLoader 6.0.0.12 and older. It has only one version, and tells everybody who has those about it, also if it's a beta:

- It has the Windows number instead of the name: 6.1.0.1 for 6.1 Beta 1, and 6.1.0.100 for 6.1. Those versions can't read the name of a beta. Never use just 6.1 for the stable version, because they read it as 6.1.0.0, which is lower than 6.1.0.1. Then nobody who chose to be told only about newer versions than the beta would be told about 6.1.
- They only show the number, so the description must say if it's a beta.
- It changes for each beta and release candidate of 6.1, and for the last time for 6.1 itself. Who installs any of these is told about later versions by updates.json. The script doesn't write the file for later versions.

To try the files before publishing them, use [fakeupdates.ps1](src/tests/fakeupdates.ps1).

## A fix while there is a beta

6.2 Beta 1 is newer than 6.1.1, so those who have the beta are not offered the fix. Put the fix in 6.2 too, and make the next beta soon after 6.1.1.
