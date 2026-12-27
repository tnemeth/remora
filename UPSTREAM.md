# Code imported from KRDC

Remora's connection engine comes from [KRDC](https://invent.kde.org/network/krdc), the KDE
remote desktop client. It is in `thirdparty/krdc/`.

**All credit for that code goes to the KRDC authors.** Remora only adapts it. KRDC is not
responsible for these adaptations.

- [Origin](#origin)
- [Imported files](#imported-files)
- [Changes made for Remora](#changes-made-for-remora)
- [KRDC bugs fixed in Remora](#krdc-bugs-fixed-in-remora)
- [Bringing over a KRDC fix](#bringing-over-a-krdc-fix)
- [Licenses](#licenses)
- [KRDC authors](#krdc-authors)


## Origin

| Item                 | Value                                      |
|----------------------|--------------------------------------------|
| Repository           | <https://invent.kde.org/network/krdc>      |
| Branch               | `master`, future version 27.04             |
| Version              | 27.03.70                                   |
| Original commit      | `19d4a73e651c1b3bf038c88cc958a142f85df51f` |
| Date of that commit  | 22 December 2026                           |
| Last commit reviewed | `ea98845e`                                 |


### Commits brought over since

| KRDC commit | Subject                                                              |
|-------------|----------------------------------------------------------------------|
| `a6045791`  | Test how RDP connections fail                                        |
| `77ec682f`  | RDP: Stop clipboard exchange when sharing is off or view only is on  |
| `cc649a44`  | RDP: Wake up less often while the session is idle                    |
| `a7a0b956`  | VNC: Stop polling while the session is idle                          |
| `859f617e`  | RDP: Don't connect around an invalid gateway or proxy                |
| `549763f5`  | RDP: Fix a crash after disconnecting during a resize                 |
| `b3e77b35`  | RDP: Check for null before using the pointer                         |
| `2f28e29f`  | RDP: Fix the port in the certificate prompt                          |
| `4bca21a5`  | RDP: Don't copy the framebuffer for every repaint on scaled displays |
| `c58ced3f`  | RDP: Repaint all of an updated area when scaled                      |
| `6592206c`  | VNC: Show the remote cursor                                          |
| `84ecb9a7`  | Fix the remote mouse position with fractional scaling                |
| `5bb16f27`  | Release all held keys when disconnecting                             |
| `5b3c010e`  | RDP: Fix the black top line of pasted images                         |
| `1f0daece`  | VNC: Forget a wrong saved password                                   |
| `8888cd3a`  | RDP: Fix black pasted images that don't state their size             |
| `ea98845e`  | RDP: Fix shifted pasted images with a short color table              |

Some of them are adapted, as KRDC split its views from its connections in `1c02de79`. That
change is left for the update to KRDC 27.04.

- `859f617e` also refuses a gateway or a proxy without an address. KRDC then connects
  directly, as its settings do not accept a missing address (`da78c177`, `ab40a371`).
- `1f0daece` comes without KRDC's tests of the keychain, which need a D-Bus server.

`05d1c6bb` (RDP: Fix a race between resizing and painting) is not needed: Remora already has
[its own fix](#rdp-crash-when-the-size-changes).

`e894c450` (RDP: Move the error messages out of RdpView) is left for the update to KRDC
27.04. It changes nothing for users and conflicts with the changes made for Remora.


## Imported files

| Folder           | Contents                                   |
|------------------|--------------------------------------------|
| `core/`          | Shared library, complete                   |
| `rdp/`           | RDP plugin, complete                       |
| `vnc/`           | VNC plugin, complete                       |
| `autotests/`     | Tests, except those of SPICE and bookmarks |
| `cmake/modules/` | `FindLibSSH.cmake`                         |

`git ls-files thirdparty/krdc` gives the full list.

KRDC's user interface and its SPICE plugin are not imported.


## Changes made for Remora

Files missing from this list are identical to KRDC's.


### `CMakeLists.txt`

This file replaces KRDC's top-level one, from which it is adapted. It only builds the
engine and its tests. All dependencies are required.

The build stops if a test is missing. KRDC skips it silently when a dependency is absent.


### `autotests/CMakeLists.txt`

- The bookmarks test is removed, as it depends on KRDC's user interface.
- The clipboard test also works with Debian's `xvfb-run`. The help of that tool does not
  mention the option KRDC looks for.


### Installing next to KRDC

Remora and KRDC can be installed together, so they share no file, setting or marker.
Names used only in the source code are unchanged, to bring over KRDC fixes easily.

| Item             | KRDC                             | Remora                             |
|------------------|----------------------------------|------------------------------------|
| Shared library   | `libkrdccore`                    | `libremora_krdccore`, private      |
| Plugins          | `krdc/krdc_*plugin`              | `remora/remora_*plugin`            |
| Settings file    | `krdcrc`                         | `remorarc`                         |
| Translations     | `krdc`                           | `remora`                           |
| Clipboard marker | `application/x-krdc-source-view` | `application/x-remora-source-view` |

- Files changed: the `CMakeLists.txt` of `core/`, `rdp/` and `vnc/`, `core/krdc.kcfg` and
  `core/remoteview.cpp`.
- KRDC's headers, settings description and settings modules are not installed.
- Messages shown to the user name Remora instead of KRDC. This changes `rdp/rdpview.cpp`,
  `rdp/rdppreferences.ui`, `vnc/vncview.cpp` and `vnc/vncpreferences.ui`.


### Passwords

- Passwords are saved in the keychain under `Remora` instead of `KRDC`. The two
  applications never read or replace each other's passwords. This changes
  `core/remoteview.cpp`.
- KRDC can save the RDP gateway and proxy passwords in its settings file, in plain text.
  These two settings are removed, with their form fields.
- The gateway password is asked for when connecting. It can then be saved in the keychain,
  as KRDC already does.
- Proxies that need a password are not supported.
- Remora keeps the list of its keychain entries in its settings, without the passwords, so
  it can delete them, all at once or one by one. This adds `core/savedpasswords`, called
  from `core/remoteview.cpp`.
- The box that saves a password is not checked, unless a saved password was refused. KRDC
  remembers the last choice for each host, in the setting `walletSupport`, which is removed.
  This changes `core/hostsettings`, `core/remoteview`, `rdp/rdpview.cpp` and `vnc/vncview`.
- A password that the user typed without saving it can stay in memory, for the next views of
  the same window. `setKeptPasswords()` of `core/remoteview` shares it between them. The
  password of the RDP gateway is not kept. This also changes `rdp/rdpview` and
  `vnc/vncview.cpp`. In `autotests/`: `rdpconnectiontest.cpp` and `sshtunneltest.cpp`.
- Files changed: `core/krdc.kcfg`, and in `rdp/`: `rdphostsettings`,
  `rdphostsettingsdialog.cpp`, `rdppreferences.ui`, `rdpsession.cpp`, `rdpsettingsform.h`,
  `rdpview.cpp` and `rdpviewfactory.cpp`.


### RDP encryption and certificates

- Encryption with TLS is required by default. RDP's own security is only offered to the
  server when this is turned off for a host.
- Each host has its own way of checking the server certificate. An unknown certificate is
  either refused, or accepted if the user agrees, as in KRDC. A host can also accept only
  the certificates of a chosen authority.
- The check against a chosen authority is Remora's own. This adds `rdp/rdpcertificate` and
  `autotests/rdpcertificatetest.cpp`.
- Accepted certificates are kept in Remora's data folder. KRDC uses FreeRDP's folder,
  shared with other applications.
- The question about the certificate always comes before the one about the password. In
  KRDC, the password comes first with the servers that do not use NLA, such as xrdp.
- Files changed: the top-level `CMakeLists.txt`, those of `rdp/` and `autotests/`, and in
  `rdp/`: `rdphostsettings`, `rdpsession` and `rdpview`. In `autotests/`: `fakerdpserver`
  and `rdpconnectiontest.cpp`.


### VNC encryption and certificates

- KRDC refuses the VNC servers that show a certificate. Remora checks it against the
  authorities of the system, or against a chosen one. An unknown certificate is either
  refused, or accepted if the user agrees, as for RDP.
- libvncclient cannot ask about a certificate. Remora takes it from the GnuTLS session when
  libvncclient refuses it. If the user accepts, Remora connects again and trusts only this
  certificate. This adds `vnc/vncservercertificate`, and a direct dependency on GnuTLS,
  which libvncclient must use.
- Accepted certificates are kept in Remora's data folder, in `vnc/server`.
- A host can require encryption with a certificate. Remora then refuses the other types
  of security before it sends a password or shows the desktop.
- A client certificate can be set for the servers that ask for one. This adds
  `vnc/vncclientcertificate`.
- Without encryption, Remora asks before it sends a user name and a password that others
  on the network could read.
- The session also handles the data that GnuTLS has already read, before it waits for the
  server.
- Files changed: the top-level `CMakeLists.txt`, those of `vnc/` and `autotests/`, and in
  `vnc/`: `vncclientthread`, `vnchostsettings` and `vncview`.
- The tests are Remora's own: `vncencryptiontest.cpp`, `fakevencryptserver` and
  `testcertificates`, in `autotests/`.


### Encryption state

- The engine tells the application how well a session is protected. Remora can then warn
  the user. This adds `encryption()` to `core/remoteview`.
- Files changed: in `rdp/`: `rdpsession` and `rdpview`. In `vnc/`: `vncclientthread` and
  `vncview`. In `autotests/`: `rdpconnectiontest.cpp`.


### SSH tunnel

- The windows that ask for a password say whether it is for the SSH server or for the VNC
  server.
- An SSH tunnel protects the connection. Remora then does not warn that a VNC session or
  password is readable on the network. This adds `usesSshTunnel()` to `core/remoteview`.
- KRDC checks the certificate of the server for `127.0.0.1`, the local end of the tunnel.
  Remora checks it for the address of the server. A certificate that the user accepted stays
  accepted, although the port of the tunnel changes each time.
- With a tunnel, RDP connects to nothing else: a proxy set in the environment is ignored.
- Files changed: the top-level `CMakeLists.txt`, `core/remoteview`, `rdp/rdpsession`,
  `rdp/rdpview.cpp`, `vnc/vncclientthread` and `vnc/vncview.cpp`. In `autotests/`:
  `CMakeLists.txt`, `sshtunneltest.cpp` and `vnctest.cpp`.
- `autotests/tunnelcertificatetest.cpp` is Remora's own.


### Network cuts

- A connection is lost when the server has not answered for 30 seconds. KRDC gives up after
  about 4 seconds with VNC, and FreeRDP after about 10. This adds `core/lostconnection`.
- KRDC does not notice that the connection of an SSH tunnel is cut. Remora does, and tells it
  as the loss of the session.
- Closing a session does not wait for the SSH server any more, as this froze the application.
  This adds `stopInBackground()` to `core/sshtunnelthread`.
- An attempt to connect to a VNC server lasts at most 20 seconds, instead of 60.
- Files changed: `core/CMakeLists.txt`, `core/remoteview.cpp`, `core/sshtunnelthread`,
  `rdp/rdpsession.cpp` and `vnc/vncclientthread`. In `autotests/`: `fakevncserver.cpp` and
  `sshtunneltest.cpp`.


### Microphone and copied passwords

- The microphone has its own setting for RDP, off by default. KRDC shares it whenever the
  sound is played on this computer.
- RDP can also keep the passwords that a password manager marks, as VNC does in KRDC.
- Files changed: in `rdp/`: `rdphostsettings`, `rdpsession.cpp` and `rdpview.cpp`. In
  `autotests/`: `rdpclipboardtest.cpp`.


### RDP printers

- An option of the server lets the remote desktop use all the printers of this computer. It
  is off by default. KRDC does not share printers.
- Files changed: in `rdp/`: `rdphostsettings` and `rdpsession.cpp`. In `autotests/`:
  `CMakeLists.txt`, `fakerdpserver` and `rdpsharedfoldertest.cpp`.


### Messages from an RDP gateway

- The user can accept or refuse the message that a gateway shows before the connection. KRDC
  always refuses it, so the connection fails.
- The other messages of the gateway go to the application. KRDC refuses them too, which can
  end the session. This adds the signal `gatewayMessage()` to `core/remoteview.h`.
- Files changed: `core/remoteview.h`, and in `rdp/`: `rdpsession` and `rdpview`. In
  `autotests/`: `CMakeLists.txt` and `rdpconnectiontest.cpp`.


### VNC mouse on a slow connection

- The mouse moves that wait to be sent are replaced by the last one. Clicks are always sent,
  where they were made.
- Files changed: `vnc/vncclientthread`. In `autotests/`: `vnctest.cpp`.


### Resolution and screenshots

- The engine tells the application the resolution of the remote desktop, even when the image
  is scaled to the window. This adds the signal `remoteResolutionChanged()` to
  `core/remoteview.h`.
- A screenshot of a VNC session has the resolution of the remote desktop, as with RDP. KRDC
  gives the image as the window shows it.
- Files changed: `core/remoteview.h`, `rdp/rdpview.cpp` and `vnc/vncview`.


### Zoom

- The engine tells the application the size of the remote desktop without zoom. Remora can
  then fit its width or its height to the window. This adds `actualSize()` to
  `core/remoteview`.
- The zoom of a VNC session does not change the size that Remora asks the server for, as
  with RDP. KRDC asks for a smaller desktop when the zoom is larger.
- Files changed: `core/remoteview`, `rdp/rdpview` and `vnc/vncview`. In `autotests/`:
  `vnctest.cpp`.


### Shortcut of the full screen

- One action of the application can keep its shortcuts while the keyboard is captured. Remora
  uses it to enter and leave the full screen. This adds `setLocalAction()` to
  `core/remoteview`.


### Shared folder during an RDP session

- The user can choose, change or stop the shared folder while connected. KRDC only reads
  it from the settings when connecting. This adds `supportsFolderSharing()`,
  `sharedFolder()` and `setSharedFolder()` to `core/remoteview`.
- `rdp/rdpremovabledrives` shares any folder, and not only the removable drives. FreeRDP's
  channel for drives is therefore always open, even when nothing is shared.
- `rdp/sharedfolderfield.cpp` does not wait for the window that chooses another folder, as
  the session can end while it is open.
- Files changed: `core/remoteview`, and in `rdp/`: `rdpremovabledrives`, `rdpsession`,
  `rdpview` and `sharedfolderfield.cpp`. In `autotests/`: `CMakeLists.txt` and
  `fakerdpserver`.
- `autotests/rdpsharedfoldertest.cpp` is Remora's own.


### Selected text

- An option of the server also shares the text that is only selected, which the middle button
  pastes. KRDC only shares the clipboard.
- Files changed: `core/hostsettings` and `core/remoteview`. In `autotests/`:
  `clipboardtest.cpp`.


### Failure messages

- Remora only shows one short sentence when a connection fails. The messages that needed
  their title to be understood are now complete sentences.
- Files changed: `core/connectionerror.cpp`, `rdp/rdpsession.cpp`, `rdp/rdpview.cpp` and
  `vnc/vncview.cpp`.


## KRDC bugs fixed in Remora


### VNC crash with low quality

With the "Low" quality, the VNC plugin looks for a menu action in KRDC's main window. The
application crashes when that window or action does not exist, as in Remora.

The plugin does not look for this action anymore. Since KRDC's fix of the VNC pointer, the
"Low" quality does not need it. This changes `vnc/vncview.cpp`, and
`autotests/vnctest.cpp` checks it.


### VNC desktop too large

A VNC server chooses the size of its desktop. KRDC accepts up to 2 GB, and all the sessions
end if this memory is not available. Remora refuses more than 512 MB, and ends only this
session. This changes `vnc/vncclientthread.cpp`. No test checks it.


### Copied text in the VNC log

With the debug messages on, KRDC writes each text copied on the server to its log. This
message is removed from `vnc/vncclientthread.cpp`.


### Pointer when only viewing

When a session is view only, KRDC shows the normal pointer, but the server then replaces
or hides it. The normal pointer now stays. A VNC server may still draw the pointer of the
remote desktop in its image. This changes `rdp/rdpview.cpp` and `vnc/vncview.cpp`. In
`autotests/`, `rdpinputtest.cpp` checks it, with an addition to `fakerdpserver`.


### RDP crash when the size changes

When the size of an RDP session changes, FreeRDP's thread replaces the image of the remote
desktop. KRDC could still be drawing the old one, already deleted, and crash.

The old image is now kept until it is drawn. This changes `rdpsession`, `rdpview.cpp` and
`rdpmonitorview.cpp`, in `rdp/`. No test checks it, as the crash depends on timing.


## Bringing over a KRDC fix

Paths in `thirdparty/krdc/` are the same as in KRDC, so most fixes should apply as they
are.

1. In a KRDC clone, list the new commits:

   ```sh
   git log ea98845e..origin/master -- core rdp vnc autotests cmake
   ```

2. Export the chosen fix, limited to the imported code:

   ```sh
   git format-patch -1 <commit> --stdout -- core rdp vnc autotests cmake > fix.patch
   ```

3. Apply it in Remora. The original author and date are kept:

   ```sh
   git am --directory=thirdparty/krdc fix.patch
   ```

4. Add the original commit number to the message, with `git commit --amend`:

   ```text
   Cherry-picked from KRDC commit <commit>.
   ```

5. Run `scripts/test.sh`.
6. Update the last commit reviewed in this file, here and in [Origin](#origin).


## Licenses

| Files                                             | License                  |
|---------------------------------------------------|--------------------------|
| All, except the following                         | GPL-2.0-or-later         |
| `core/shortcutinhibition_p.h`                     | LGPL, with a choice      |
| `core/waylandinhibition.cpp`                      | LGPL, with a choice      |
| `core/waylandinhibition_p.h`                      | LGPL, with a choice      |
| `core/keyboard-shortcuts-inhibit-unstable-v1.xml` | MIT, text in the file    |
| `cmake/modules/FindLibSSH.cmake`                  | BSD-3-Clause             |

The LGPL files offer a choice between `LGPL-2.1-only`, `LGPL-3.0-only` and
`LicenseRef-KDE-Accepted-LGPL`.

A few KRDC files have no header: `CMakeLists.txt`, `.ui`, `.kcfg`, `.kcfgc`, `.json` and
`README.md`. They follow KRDC's general license, GPL-2.0-or-later.

The texts are in `LICENSES/`. Every file keeps its original header.


## KRDC authors

The roles and copyrights below are the ones KRDC shows in its About dialog.

| Person                                 | Role in KRDC                     |
|----------------------------------------|----------------------------------|
| Urs Wolfer                             | Developer, maintainer            |
| Tony Murray                            | Developer                        |
| Tim Jansen                             | Former developer                 |
| Arend van Beelen jr.                   | Initial RDP backend              |
| Brad Hards                             | KRDC project mentor, GSoC 2007   |
| LibVNCServer / LibVNCClient developers | VNC client library               |

- © 2007-2016 Urs Wolfer
- © 2001-2003 Tim Jansen
- © 2002-2003 Arend van Beelen jr.
- © 2000-2002 Const Kaplinsky
- © 2000 Tridia Corporation
- © 1999 AT&T Laboratories Boston
- © 1999-2003 Matthew Chapman
- © 2009 Collabora Ltd

The imported files also carry the copyrights of Fabio Bas, Tony Murray, Arjen Hiemstra,
AceLan Kao, Rafał Lalik, David Redondo, Ilya Pominov, Andreas Schneider, Klarälvdalens
Datakonsult AB (KDAB), Red Hat Inc. and "KRDC Contributors".


### People named in commit messages

These people provided a patch or an idea without being the author of the commit:
akallabeth, Eduard Valiauka, Corentin Chary, Wouter Van Meir, deadeyes, Søren Holm,
Artem S. Tashkinov, Robin Pedersen, Flavio Stanchina, Sergei Reznikov.


### All contributors

This list comes from KRDC's full Git history, up to the original commit. It is sorted by
number of commits. Translation bots are left out.

Urs Wolfer, Tony Murray, Tim Jansen, Fabio Bas, Laurent Montel, Albert Astals Cid,
Heiko Becker, Friedrich W. H. Kossebau, Brad Hards, Christoph Feck, Nicolas Fella,
Abner Silva, Arend van Beelen jr., Dirk Mueller, Stephan Binner, Arjen Hiemstra, AceLan
Kao, Shaheed Haque, Burkhard Lück, Guillaume Pothier, Malcolm Hunter, David Faure,
Stephan Kulow, Alexander Neundorf, Andreas Kling, Jeremy Whiting, Pino Toscano,
Alexander Lohnau, David Gross, George Kiagiadakis, Justin Zobel, Nicolas Höft,
Scarlett Moore, Aleix Pol, Jakub Stachowski, Paul Brown, Jaison Lee, Nick Haghiri,
Waldo Bastian, Yuri Chornoivan, Arno Möller, Fabian Lesniak, Harald Sitter, Oleg
Chernovskiy, Aaron J. Seigo, Alexander Volkov, Carlo Segato, Daniel Molkentin, Jonathan
Riddell, Luca Carlon, Luke Dashjr, Nadeem Hasan, Robert Hoffmann, Adriaan de Groot,
Andreas Sturmlechner, Andrew Coles, Caleb Tennis, Chusslove Illich, Frerich Raabe, Ilya
Pominov, Kevin Funk, Luboš Luňák, Luigi Toscano, Richard Johnson, Wolfgang Bauer,
Adrian Schroeter, Allen Winter, André Wöbbeking, Aurélien Gâteau, Benjamin Meyer,
Bram Schoenmakers, Carl Schwan, Christian Ehrlicher, Dariusz Mikulski, Dominique
Devriese, Fabio Pedretti, Frank Karlitschek, Gabriel Souza Franco, Helge Deller,
Jakob Petsovits, Johnny Jazeix, Jordan Callicoat, Luciano Montanaro, Matthias Fuchs,
Michal Belica, Peter Penz, Pradeepto Bhattacharya, Rafał Lalik, Raphael Kubo da Costa,
Raresh Rus, Thiago Macieira, Wendi Gan, Wilco Greven, Aaron Rainbolt, Adam Hill,
Ahmad Samir, Akseli Lahtinen, Andrea Scarpino, Andreas Pakulat, Andrius Štikonas,
Andy Fawcett, Andy Goossens, Antenore Gatta, Antonio Larrosa Jimenez, Balló György,
Ben Cooksley, Ben Klopfenstein, Boudhayan Bhattacharya, Branislav Klocok, Cedric
Bregardis, Chris Howells, Christopher Chan, Cornelius Schumacher, Curious J Tuber,
Daniel Teske, Dario Freddi, David Edmundson, David Redondo, Dezheng He, Dickson Wu,
Eike Hein, Enrique Melendez, Eugene Zelenko, Fingerless Gloves, Florian Reinhard,
Gustavo P. Boiko, Ivor Hewitt, James Ots, Jan Grulich, Jeff Mitchell, Jekyll Wu,
John Tapsell, Jonathan Singer, Joshua Goins, Julius Enriquez, Kai Uwe Broulik,
Kunda Ki, Kurt Pfeifle, Kyle McColgan, Lamarque V. Souza, Lauri Watts, Lukáš Tinkl,
Manolo Valdes, Marco Martin, Marius P, Matthew Dawson, Michael Drueing, Mike Gilbert,
Nate Graham, Nick Shaforostoff, Nicolas Lécureuil, Oliver Beard, Olivier Goffart,
Oswald Buddenhagen, Patrick Spendrin, Peter Eszlari, Philipp Kiemle, Rajeesh K V,
Reza Arbab, Richard Smith, Rohan McGovern, Roman Katichev, Ryan Cumming, Schrijvers
Luc, Shimotake Kasumi, Simon Hausmann, Stefan Asserhäll, Sune Vuorela, TJ Griffiths,
Tom Albers, Torsten Rahn, Victor Nova, Werner Trobin, Yichao Yu, Zifan Xue, Ömer
Fadıl Usta, 七弦 李.
