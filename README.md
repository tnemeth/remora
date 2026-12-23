# Remora

Remora is a remote desktop manager for KDE Plasma 6. It supports the RDP and VNC
protocols.

The project is just starting. The application only shows an empty window.


## Build and package

Docker is the only tool you need.

| Command                   | Effect                                  |
|---------------------------|-----------------------------------------|
| `scripts/image.sh`        | Builds the Docker image                 |
| `scripts/build.sh`        | Compiles the application                |
| `scripts/test.sh`         | Runs the tests                          |
| `scripts/package.sh`      | Creates the Debian package in `dist/`   |
| `scripts/check.sh`        | Tests the package in a fresh container  |
| `scripts/run.sh`          | Runs the application from the container |
| `scripts/shell.sh`        | Opens a shell in the container          |
| `scripts/test-servers.sh` | Starts or stops the test servers        |
| `scripts/clean.sh`        | Deletes the generated files             |

Run `scripts/image.sh` again before creating a package for another machine. This keeps the
image up to date with Debian testing.

The scripts compile four files at a time and give the container 4 GB of memory. To change
this:

```sh
JOBS=8 BUILD_MEMORY=8g scripts/build.sh
```


## Test servers

Two containers provide an RDP server and a VNC server to try Remora on:

```sh
scripts/test-servers.sh start    # builds and starts both servers
scripts/test-servers.sh status   # shows whether they are running
scripts/test-servers.sh stop     # stops and deletes them
```

| Server | Address                 | Account | Password     |
|--------|-------------------------|---------|--------------|
| RDP    | `rdp://127.0.0.1:13389` | `alice` | `alice-test` |
| RDP    | `rdp://127.0.0.1:13389` | `admin` | `admin-test` |
| VNC    | `vnc://127.0.0.1:15900` | none    | `vnc-test`   |

These passwords are public, so the servers only listen on the local machine. To use them
from another one, forward their ports when connecting with SSH:

```sh
ssh -L 13389:127.0.0.1:13389 -L 15900:127.0.0.1:15900 <build machine>
```


## Install on Debian testing

Copy the contents of `dist/` to the machine, then run this command in that folder:

```sh
sudo apt install ./remora_*.deb
```


## Uninstall

```sh
./uninstall.sh          # removes the package
./uninstall.sh --data   # also removes the passwords, settings and cache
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
