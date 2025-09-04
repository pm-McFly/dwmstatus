{ pkgs, ... }:

{
  packages = [
    pkgs.xorg.libX11
    pkgs.alsa-lib
  ];

  languages.c.enable = true;

  # See full reference at https://devenv.sh/reference/options/
}
