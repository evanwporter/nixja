final:
final.mkMesonPackage {
    name = "test-systemd";
    inherit (final.systemd)
        src
        buildInputs
        nativeBuildInputs
        ;
    # TODO: Idk what this does or why its needed
    # stdenv splits mesonFlags on whitespace; preserve the NTP server list as
    # one argument in the array consumed by the Meson setup hook.
    mesonFlags = builtins.filter (
        flag: !(final.lib.hasPrefix "-Dntp-servers=" flag)
    ) final.systemd.mesonFlags;
    preConfigure = ''
        mesonFlagsArray+=(${final.lib.escapeShellArgs (builtins.filter (final.lib.hasPrefix "-Dntp-servers=") final.systemd.mesonFlags)})
    '';
    target = "systemd";
}
