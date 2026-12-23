# Remora

Remora is a remote desktop manager for KDE Plasma 6. It supports the RDP and VNC
protocols.

The project is just starting. The application only shows an empty window.


## Build and package

Docker is the only tool you need.

| Command              | Effect                                  |
|----------------------|-----------------------------------------|
| `scripts/image.sh`   | Builds the Docker image                 |
| `scripts/build.sh`   | Compiles the application                |
| `scripts/test.sh`    | Runs the tests                          |
| `scripts/package.sh` | Creates the Debian package in `dist/`   |
| `scripts/check.sh`   | Tests the package in a fresh container  |
| `scripts/run.sh`     | Runs the application from the container |
| `scripts/shell.sh`   | Opens a shell in the container          |
| `scripts/clean.sh`   | Deletes the generated files             |

Run `scripts/image.sh` again before creating a package for another machine. This keeps the
image up to date with Debian testing.


## Install on Debian testing

Copy the contents of `dist/` to the machine, then run this command in that folder:

```sh
sudo apt install ./remora_*.deb
```


## Uninstall

```sh
./uninstall.sh          # removes the package
./uninstall.sh --data   # also removes the settings and the cache
```


## Credits

Remora's connection engine comes from [KRDC](https://invent.kde.org/network/krdc), the KDE
remote desktop client. **All credit for that code goes to its authors:**

- Urs Wolfer, developer and maintainer;
- Tony Murray, developer;
- Tim Jansen, former developer;
- Arend van Beelen jr., initial RDP backend;
- all the other KRDC contributors, listed in [UPSTREAM.md](UPSTREAM.md).

`UPSTREAM.md` also describes the imported files and the changes made for Remora.

Remora is an independent project. It is neither published nor endorsed by KDE.


## License

GPL-2.0-or-later. A few KRDC files use another free license, given in
[UPSTREAM.md](UPSTREAM.md). The texts are in `LICENSES/`.
