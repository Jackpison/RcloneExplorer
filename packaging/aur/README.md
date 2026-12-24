# AUR package

`rclone-explorer-bin` is for Arch Linux, Manjaro, EndeavourOS and others that use the AUR. `make_pkgbuild.py` writes its files; every push tests them in an Arch Linux container (`packaging/linux/test-aur.sh`). Each release has them ready in its `aur-<version>` artifact.

**Once:** make an account on <https://aur.archlinux.org>, make a key and paste its public half (`aur.pub`) into *My Account → SSH Public Key*:

```
ssh-keygen -t ed25519 -f ~/.ssh/aur
```

Then tell SSH to use it, in `~/.ssh/config`:

```
Host aur.archlinux.org
  IdentityFile ~/.ssh/aur
  User aur
```

**For each release:** download and unzip the `aur-<version>` artifact, then

```
git -c init.defaultBranch=master clone ssh://aur@aur.archlinux.org/rclone-explorer-bin.git
```

copy the three files (`PKGBUILD`, `.SRCINFO`, `LICENSE`) into that folder, and in it

```
git add PKGBUILD .SRCINFO LICENSE
git commit -m "Update to <version>"
git push
```
