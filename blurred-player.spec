Name:           blurred-player
Version:        0.4.0
Release:        1%{?dist}
Summary:        Frosted superellipse GTK4 video player for the Blurred Desktop Suite
License:        GPL-3.0-or-later
URL:            github.com
Source0:        %{name}-%{version}.tar.gz
BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  pkgconfig(gtk4)
BuildRequires:  pkgconfig(gio-2.0)
%description
Hardware-accelerated GTK4 video player with superellipse frosted glass styling,
drag-and-drop playback, and live Blurred Desktop theme synchronization.
%prep
%autosetup
%build
%make_build PREFIX=%{_prefix}
%install
%make_install PREFIX=%{_prefix}
%files
%{_bindir}/blurred_player
%{_datadir}/blurred_player/player.css
%{_datadir}/applications/blurred_player.desktop
%{_datadir}/icons/hicolor/scalable/apps/blurred_player.svg
