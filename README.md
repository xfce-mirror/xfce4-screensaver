[![License](https://img.shields.io/badge/License-GPL%20v2-blue.svg)](https://gitlab.xfce.org/apps/xfce4-screensaver/-/blob/master/COPYING)

# xfce4-screensaver

xfce4-screensaver is a screen saver and locker for the
[Xfce](https://www.xfce.org/) desktop environment that aims to have simple,
sane, secure defaults and be well integrated with the desktop.

The project provides several components:

* `xfce4-screensaver`: the daemon that tracks idle time, runs the screensavers
  and locks the screen.
* `xfce4-screensaver-dialog`: the unlock dialog, run by the daemon to check
  the password.
* `xfce4-screensaver-preferences`: the settings dialog.
* `xfce4-screensaver-command`: a command-line tool to control and query the
  daemon over D-Bus (e.g. `xfce4-screensaver-command --lock`).
* A few built-in screensavers (floaters, popsquares, slideshow).

It is a port of [MATE Screensaver](https://github.com/mate-desktop/mate-screensaver),
itself a port of [GNOME Screensaver](https://gitlab.gnome.org/Archive/gnome-screensaver),
tightly integrated with the Xfce libraries and the Xfconf configuration
backend. X11 and Wayland (experimental) are supported.

----

### Homepage

[xfce4-screensaver documentation](https://docs.xfce.org/apps/xfce4-screensaver/start)

### Changelog

See [NEWS](https://gitlab.xfce.org/apps/xfce4-screensaver/-/blob/master/NEWS) for
details on changes and fixes made in the current release.

### Source Code Repository

[xfce4-screensaver source code](https://gitlab.xfce.org/apps/xfce4-screensaver)

### Download a Release Tarball

[xfce4-screensaver archive](https://archive.xfce.org/src/apps/xfce4-screensaver)
    or
[xfce4-screensaver tags](https://gitlab.xfce.org/apps/xfce4-screensaver/-/tags)

### Required Packages

See [meson.build](meson.build) for the required dependencies and their minimum
versions.

Some features depend on optional packages and can be turned on or off with
Meson options:

* X11 support (option `x11`): libX11, libXext, libXScrnSaver, libxklavier,
  libwnck and GTK built with the X11 backend.
* Wayland support (option `wayland`, experimental): libxfce4windowing,
  libwlembed, wayland-protocols and GTK built with the Wayland backend.
* Authentication (option `authentication-scheme`): PAM for `pam`, libcrypt for
  `pwent`.
* Session manager integration (option `session-manager`): libsystemd for
  `systemd`, libelogind for `elogind`.
* Documentation (option `docs`): xmlto and docbook-xml.

At least one of X11 or Wayland must be enabled, otherwise the configuration
fails.

### Installation

From source code repository:

    % cd xfce4-screensaver
    % meson setup build
    % meson compile -C build
    % meson install -C build

From release tarball:

    % tar xf xfce4-screensaver-<version>.tar.xz
    % cd xfce4-screensaver-<version>
    % meson setup build
    % meson compile -C build
    % meson install -C build

#### Build Options

Build options are passed to `meson setup`. Run `meson configure build` to list
all of them with their current values.

The optional features accept `auto` (enabled only if their dependencies are
found), `enabled` (the configuration fails if the dependencies are missing) or
`disabled`. X11 defaults to `auto`, Wayland to `disabled`. For example, to build
with Wayland support only:

    % meson setup build -Dx11=disabled -Dwayland=enabled

Passwords are checked with PAM by default. Use `-Dauthentication-scheme=` to
choose `helper` (an external program set with `-Dpasswd-helper=<path>`),
`bsdauth` (OpenBSD), `pwent` or `none` (locking disabled). If the PAM auth type
is not detected correctly, set `-Dpam-auth-type=common` or `system`.

Other options:

* `xscreensaverhackdir`: directory with the XScreenSaver hacks (autodetected,
  `no` to disable).
* `kbd-layout-indicator`: keyboard layout indicator (X11 only, default `true`).
* `docdir`: where to install the documentation (autodetected).
* `pam-prefix`: where to install the PAM files (default: sysconfdir).
* `linux-pam-localedir`: Linux-PAM locale directory, used to filter
  authentication messages (autodetected).
* `shadow`: shadow password support for the `pwent` scheme (default `true`).

With `bsdauth` or `pwent` with shadow passwords, the dialog must be setuid root
after installation:

    % chown root:root $libexecdir/xfce4-screensaver-dialog
    % chmod +s $libexecdir/xfce4-screensaver-dialog

### Uninstallation

From source code repository or tarball:

    $ ninja uninstall -C build

### Known Issues

* Embedding a keyboard into the window (`/embedded-keyboard-enabled`) may not
  work: Onboard crashes when embedded.

### Reporting Bugs

Visit the [reporting bugs](https://docs.xfce.org/apps/xfce4-screensaver/bugs)
page to view currently open bug reports and instructions on reporting new bugs
or submitting bugfixes.

Please include your operating system and version, and the output of
`xfce4-screensaver-command --version`. For debug output, start
xfce4-screensaver with the `./src/debug-screensaver.sh` script.
