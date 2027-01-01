# Chocolatey package

`rclone-explorer` is for people who install programs with [Chocolatey](https://chocolatey.org) on Windows. `make_package.py` writes its files. After every release the *Scoop, winget and Homebrew* workflow makes the package, installs the version before it, upgrades, starts the app and uninstalls it (`tools/windows-tests/chocolatey.ps1`). The finished `.nupkg` is in the `package-test-chocolatey` artifact of that run.

**Once:** make an account on <https://community.chocolatey.org>, install Chocolatey, and save the API key from the account page (in PowerShell as administrator):

```
choco apikey add --source "https://push.chocolatey.org/" --key "<your key>"
```

**For each release:** unzip the artifact, then

```
choco push rclone-explorer.<version>.nupkg --source "https://push.chocolatey.org/"
```

Automatic checks start after about 30 minutes, then a person reviews it. Answer their emails within 20 days. To fix something, push the same version again while it is in review.
