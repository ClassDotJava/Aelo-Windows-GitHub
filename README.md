# Aelo Viewer for Windows

The Windows build kit targets x64 and uses the viewer revision and source overlay pinned in `source-lock.json`. It builds the Aelo Viewer setup executable and its matching source archive.

## Publish this repository

In GitHub Desktop, choose **File → Add local repository**, select this folder, then choose **Publish repository**. Use `Aelo-Windows-GitHub` or your preferred name. Review the repository’s visibility before publishing. [GitHub Desktop guide](https://docs.github.com/en/desktop/adding-and-cloning-repositories/adding-an-existing-project-to-github-using-github-desktop)

## Build on GitHub Actions

1. Open **Actions → Build Aelo for Windows → Run workflow** on the default branch.
2. Choose **check** to verify the source and runner tools, **configure** to generate the Visual Studio build, or **build** to compile and package the installer. Start with one compile job.
3. Open the successful build run and download the **Aelo-Windows-x64** artifact. Extract its `Setup.exe`, matching `Source.zip` and `SHA256SUMS.txt`. A separate build log is available for troubleshooting.

This workflow uses GitHub’s `windows-2022` runner with Visual Studio 2022, Python 3.12 and NSIS. It runs when manually started. Unsigned builds need a clean Windows installation, login, and uninstall test before distribution. [Windows runner software](https://github.com/actions/runner-images/blob/main/images/windows/Windows2022-Readme.md)

## Build locally

Install Git for Windows, Python 3.12, Visual Studio 2022 with Desktop development with C++, and NSIS 3. Then run `BUILD_INSTALLER.cmd`. The files are written to `dist`.

## Publish a Windows download

Attach the tested setup executable, matching source archive and checksums to a public GitHub Release. Keep the matching source available for each distributed build and follow the [Aelo release checklist](AELO_VIEWER_DIRECTORY.md).

In [Aelo Release Studio](https://aelo-viewer-website-production.up.railway.app/studio), choose **New release** or edit the existing release. Enter the version, channel and corresponding source link. Paste the GitHub asset URL for the setup executable into **Windows → Intel / AMD · x64** and click **Publish release**. Alpha builds can use the **Preview** channel.
