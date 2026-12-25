%ifarch aarch64
%undefine source_date_epoch_from_changelog
%endif

Name:           kfritz
Version:        0.6.2
Release:        1%{?dist}
Summary:        KDE Plasma 6 callmonitor plasmoid for the AVM FRITZ!Box

License:        GPL-3.0-or-later
URL:            https://github.com/Agundur-KDE/kfritz
Source0:        _service

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  gettext
BuildRequires:  pkgconfig(openssl)
BuildRequires:  extra-cmake-modules
BuildRequires:  cmake(LayerShellQt) >= 6.1
BuildRequires:  qt6-base-devel
BuildRequires:  qt6-declarative-devel
BuildRequires:  kf6-kcoreaddons-devel
BuildRequires:  kf6-ki18n-devel
BuildRequires:  kf6-knotifications-devel

# Runtime QML imports needed by the headless registration test.
BuildRequires:  qt6-declarative-imports
BuildRequires:  kf6-kcmutils-imports
BuildRequires:  kf6-kdeclarative-imports
BuildRequires:  kf6-kirigami-imports
BuildRequires:  kf6-prison-imports
BuildRequires:  libplasma6-components
BuildRequires:  cmake(Plasma)


Requires:       plasma6-workspace
Requires:       kf6-prison-imports

%description
KFritz is a KDE Plasma 6 Plasmoid that connects to your AVM FRITZ!Box and
displays real-time incoming calls. It shows the caller name and number,
maintains a history of recent calls, and integrates with the KDE
notification system for alerts.

# Generate matching debug packages even when the OBS debug flag is disabled.
# Disable RPM's automatic package generation to avoid duplicate subpackages.
%undefine _enable_debug_packages
%debug_package

%prep
%setup -q -c -T

shopt -s nullglob
picked=""
for d in %{_sourcedir}/kfritz-* %{_sourcedir}/KFritz-* %{_sourcedir}/kfritz ; do
  if [ -d "$d" ] && [ -f "$d/CMakeLists.txt" ]; then
    picked="$d"
    break
  fi
done

if [ -n "$picked" ]; then
  cp -a "$picked"/. .
else
  for f in %{_sourcedir}/* ; do
    base="$(basename "$f")"
    case "$base" in
      *.spec|*.dsc|*.changes|*.obsinfo|_service|service_attic|screenshot|*.patch)
        continue ;;
    esac
    cp -a "$f" .
  done
fi

%build
%cmake \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_TESTING=ON \
  -DCMAKE_INSTALL_PREFIX=%{_prefix} \
  -DKDE_INSTALL_USE_QT_SYS_PATHS=ON \
  -DKDE_INSTALL_QMLDIR=%{_qt6_qmldir} \
  -DKDE_INSTALL_PLUGINDIR=%{_qt6_plugindir}
%cmake_build

%install
%cmake_install
%find_lang plasma_applet_de.agundur.kfritz

%check
%ctest

%files -f plasma_applet_de.agundur.kfritz.lang
%license LICENSE*
%doc README*
%{_datadir}/plasma/plasmoids/de.agundur.kfritz/
%dir %{_qt6_qmldir}/de
%dir %{_qt6_qmldir}/de/agundur
%{_qt6_qmldir}/de/agundur/kfritz/
%{_datadir}/knotifications6/kfritz.notifyrc
%{_datadir}/metainfo/de.agundur.kfritz.appdata.xml

%changelog
* Fri Dec 25 2026 Alec <info@agundur.de> - 0.6.2
- Generate separate debuginfo and debugsource RPMs for troubleshooting
- Correct language metadata, source declaration and changelog macro escaping
- Run automated tests on all build targets, including Plasma 6.4 on Leap 16.0

* Sat Dec 19 2026 Alec <info@agundur.de> - 0.6.1
- Apply changed FRITZ!Box credentials to the guest Wi-Fi controls immediately
- Refresh the status bar backend when its network settings change

* Fri Dec 18 2026 Alec <info@agundur.de> - 0.6.0
- Add optional internet status and live connection diagnostics in the widget
- Toggle guest Wi-Fi and display resizable QR codes with panel context actions
- Add error dialogs, translations and KDE Prison QML runtime dependency
- Keep local call monitoring available during an internet connection loss

* Tue Dec 15 2026 Alec <info@agundur.de> - 0.5.1
- Display encrypted ScreenRing caller ID separately from call status
- Keep existing mobile alerts and pairing compatible

* Sun Nov 22 2026 Alec <info@agundur.de> - 0.5.0
- Receive encrypted incoming mobile-call alerts from ScreenRing Phone
- Add opt-in LAN receiver, pairing settings and authenticated delivery receipts
- Preserve direct FRITZ!Box monitoring, caller blocklists and the existing OSD
- Document the separately downloaded signed Android companion APK

* Thu Nov 12 2026 Alec <info@agundur.de> - 0.4.1
- Fix compilation with older LayerShellQt releases and strict undefined-macro checks

* Thu Nov 12 2026 Alec <info@agundur.de> - 0.4.0
- Add optional call overlay for Plasma Wayland with font, color and position
  settings and an immediate preview
- Keep blocked calls silent and preserve existing notifications and sounds
- Complete translations for all five supported languages
- Add LayerShellQt build dependency

* Thu Jul 09 2026 Alec <info@agundur.de> - 0.2.4
- Fixed missed calls reappearing after a restart: checkMissedCalls() relied
  solely on the FritzBox honoring the &id= URL filter on GetCallList;
  entries are now also filtered locally against LastSeenCallId, so
  already-seen calls stay gone even if the box ever returns more than
  requested

* Thu Jul 09 2026 Alec <info@agundur.de> - 0.2.3
- Added 5s timeout to all FritzBox network calls, so an unreachable box
  no longer hangs the widget/QML engine indefinitely
- Fixed GetCallList parsing: caller number was read from a non-existent
  <CallerNumber> tag instead of <Caller> — every missed-call number was
  silently empty, which also broke blocklist matching for those calls
- Fixed blocklist/contacts matching for AVM's wildcard phonebook entries
  (trailing '*' = prefix match), common in bulk-imported spam lists
- Missed calls now sort newest-first; added an unread-count badge
- Added phonebook auto-sync (daily/weekly) for all assigned Contacts/
  Blocklist phonebooks, not just the blocklist
- Added setup_test.sh for diagnosing FritzBox-side connectivity issues
- Removed the call-back button explored during development —
  X_AVM-DE_DialNumber (X_VoIP TR-064 service) fails for third-party
  clients regardless of permissions or box config

* Thu Jul 09 2026 Alec <info@agundur.de> - 0.2.2
- Fixed TR-064 auth: a preemptive Basic Authorization header stopped Qt
  from negotiating Digest auth, which FRITZ!Box requires — every SOAP
  call was failing with 401
- Fixed the phonebook list in Settings never refreshing after a fetch
  (missing phonebookDownloaded signal emission)
- Added a visible explanation of the Contacts/Blocklist write-target
  concept in Settings
- Brought all 5 translations (de/fr/es/nl/ru) up to date with the
  Contacts/Blocklist feature

* Wed Jul 08 2026 Alec <info@agundur.de> - 0.2.1
- Fixed OBS build failure: %%files was missing %%dir declarations for
  %%{_qt6_qmldir}/de and .../de/agundur, so the RPM lint step flagged
  them as unowned directories

* Wed Jul 08 2026 Alec <info@agundur.de> - 0.2.0
- Sound on incoming call, phonebook/blocklist quick-actions with
  configurable read/write targets, missed-call catch-up on startup
- Fixed "KKFritz" typo in metadata.json Name

* Wed Jul 08 2026 Alec <info@agundur.de> - 0.1.1
- First automated OBS release via GitHub Actions obs-submit.yml (was
  maintained by hand until now — spec had drifted to include unused
  BuildRequires like libcurl/libssh/libsystemd and was shipping raw
  plugin/*.cpp,*.h as installed data files)
- Fixed %%files to match the corrected CMake install rules (source files
  no longer installed anywhere)
- Pruned BuildRequires to what the plugin actually links against
