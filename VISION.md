# Vision

**Remora lets anyone with several remote computers reach each of them in a few clicks, and
always know whether the connection is safe.**


## For whom

- People who manage several computers, at work or at home, from KDE Plasma.
- People who only want to open one remote desktop, without learning about protocols.


## What matters

- **The servers come first.** Remora keeps them in a list, with their groups, settings
  and history. A session is one click away.
- **One window for each session.** Remote desktops can be side by side, on several
  screens, and managed like any other window.
- **Safe by default, and clear about it.** Remora says when a session is not encrypted,
  or when its server is not verified. Passwords are only in the system wallet.
- **Your data stays yours.** The list, the settings and the history stay on your
  computer. Remora has no account, no online service, and sends no statistics.
- **Texts that anyone can understand.** An error says what happened and what to do. The
  technical details are one click further.


## What Remora does not do

- It is not a remote desktop server: it does not share your own screen.
- It does not manage servers beyond opening their desktop: no monitoring, no deployment.
- It does not replace a file manager. It opens the one of the system.


## Remora and KRDC

KRDC is the remote desktop client of KDE. Remora uses its connection engine, and both
can be installed together.

They differ in their interface. KRDC opens the sessions in the tabs of one window.
Remora is built around a list of servers, and gives each session its own window. This
changes the whole interface, which is why it is another application and not a change of
KRDC.

The engine stays shared as much as possible:

- Remora follows the changes of KRDC, and lists its own in [UPSTREAM.md](UPSTREAM.md);
- a correction that also helps KRDC should go to KRDC.


## Where it goes

- Now: make RDP and VNC reliable, with more people trying them on real servers.
- Next: remote desktops on several screens.
- Later, if people need it: the SPICE protocol.
