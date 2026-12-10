{
  description = "Jet2 (Jet Set Radio Future PC port) native Linux and msvc-wine build environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    msvc-wine = {
      url = "github:mstorsjo/msvc-wine";
      flake = false;
    };
    dlss = {
      url = "github:NVIDIA/DLSS";
      flake = false;
    };
    jet2-decomp = {
      url = "github:2Jet2Set/Jet2Decomp/2dce76fc971d06adcc3565ad6ec5f31a65eeac49";
      flake = false;
    };
  };

  outputs =
    {
      self,
      nixpkgs,
      msvc-wine,
      dlss,
      jet2-decomp,
    }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };

      dxcZip = pkgs.fetchurl {
        url = "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/dxc_2026_11_26.zip";
        hash = "sha256-w6Oirkh7gJB2cesrFBdJqHX+MW9Q3iKNG/IOuWN08RM=";
      };
      dxc = pkgs.runCommand "dxc-1.10.2611" { nativeBuildInputs = [ pkgs.python3 ]; } ''
        python3 - "${dxcZip}" "$out" <<'PY'
        import os, sys, zipfile
        with zipfile.ZipFile(sys.argv[1]) as z:
            for info in z.infolist():
                rel = info.filename.replace("\\", "/").lstrip("/")
                if not rel or rel.endswith("/"):
                    continue
                dest = os.path.join(sys.argv[2], rel)
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                with z.open(info) as src, open(dest, "wb") as dst:
                    dst.write(src.read())
        PY
      '';

      setupMsvc = pkgs.writeShellApplication {
        name = "jet2-setup-msvc";
        runtimeInputs = [
          pkgs.python3
          pkgs.msitools
          pkgs.cabextract
          pkgs.p7zip
          pkgs.unzip
          pkgs.curl
          pkgs.wineWow64Packages.stable
          pkgs.coreutils
          pkgs.findutils
        ];
        text = ''
          dest="''${1:-$PWD/.local/msvc}"
          if [ -x "$dest/bin/x64/cl" ]; then
            echo "MSVC already installed in $dest"
            exit 0
          fi
          mkdir -p "$dest"
          export WINEPREFIX="$PWD/.local/wineprefix"
          export WINEDLLOVERRIDES="mscoree,mshtml="
          export DISPLAY=""
          export WINEDEBUG="-all"
          if [ ! -d "$dest/vc" ]; then
            echo "Downloading MSVC Build Tools and Windows SDK into $dest..."
            python3 "${msvc-wine}/vsdownload.py" --accept-license --dest "$dest" --host-arch x64 --only-host
          fi
          tmp="$(mktemp -d)"
          trap 'rm -rf "$tmp"' EXIT
          cp -r "${msvc-wine}"/* "$tmp/"
          chmod -R u+w "$tmp"
          "$tmp/install.sh" "$dest"
          echo "MSVC installed in $dest"
        '';
      };

      nativeLibPath = pkgs.lib.makeLibraryPath [
        pkgs.sdl3
        pkgs.vulkan-loader
        pkgs.openssl
        pkgs.llvmPackages.libcxx
        pkgs.directx-shader-compiler
        pkgs.wayland
        pkgs.libxkbcommon
        pkgs.xorg.libX11
        pkgs.xorg.libXcursor
        pkgs.xorg.libXext
        pkgs.xorg.libXfixes
        pkgs.xorg.libXi
        pkgs.xorg.libXrandr
        pkgs.xorg.libXScrnSaver
        pkgs.pipewire
        pkgs.alsa-lib
        pkgs.libpulseaudio
      ];

      runJet2 = pkgs.writeShellApplication {
        name = "jet2-run";
        runtimeInputs = [ pkgs.wineWow64Packages.stable ];
        text = ''
          game_dir="''${JET2_GAME_DIR:-$HOME/Games/Jet2}"

          # Inherit live Wayland/X11 session variables when a shell predates a compositor restart.
          if command -v systemctl >/dev/null 2>&1; then
            while IFS='=' read -r k v; do
              case "$k" in
                WAYLAND_DISPLAY) [ -z "''${WAYLAND_DISPLAY:-}" ] && export WAYLAND_DISPLAY="$v" ;;
                DISPLAY) [ -z "''${DISPLAY:-}" ] && export DISPLAY="$v" ;;
                XAUTHORITY) [ -z "''${XAUTHORITY:-}" ] && [ -r "$v" ] && export XAUTHORITY="$v" ;;
              esac
            done < <(systemctl --user show-environment 2>/dev/null || true)
          fi

          # Prefer the native Linux binary unless JET2_WINE=1 is set.
          if [ "''${JET2_WINE:-0}" != "1" ]; then
            native_bin=""
            for cand in "$game_dir/jsrf" "$game_dir/jsrf_wide" "$PWD/jsrf" "$PWD/jsrf_wide"; do
              if [ -x "$cand" ]; then
                native_bin="$cand"
                break
              fi
            done
            if [ -n "$native_bin" ]; then
              export LD_LIBRARY_PATH="${nativeLibPath}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
              cd "$game_dir"
              exec "$native_bin" "$@"
            fi
          fi

          if [ ! -f "$game_dir/jsrf.exe" ] && [ -f "$PWD/jsrf.exe" ]; then
            game_dir="$PWD"
          fi
          if [ ! -f "$game_dir/jsrf.exe" ]; then
            echo "jsrf / jsrf.exe not found in $game_dir (set JET2_GAME_DIR to override)" >&2
            exit 1
          fi

          if [ -z "''${XAUTHORITY:-}" ] || [ ! -r "''${XAUTHORITY:-}" ]; then
            rt="''${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
            for xa in "$rt"/xauth_* "$HOME/.Xauthority"; do
              if [ -r "$xa" ]; then
                export XAUTHORITY="$xa"
                break
              fi
            done
          fi
          export DISPLAY="''${DISPLAY:-:0}"

          # Provide 64-bit and 32-bit FreeType/Fontconfig so Proton Wine doesn't spam font errors.
          ft_libs="${pkgs.freetype}/lib:${pkgs.pkgsi686Linux.freetype}/lib:${pkgs.fontconfig.lib}/lib:${pkgs.pkgsi686Linux.fontconfig.lib}/lib"
          export LD_LIBRARY_PATH="''${LD_LIBRARY_PATH:+$LD_LIBRARY_PATH:}$ft_libs"

          proton_dir="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files/bin"
          use_steam_run=0
          if [ -x "$proton_dir/wine" ]; then
            export PATH="$proton_dir:$PATH"
            export WINESERVER="$proton_dir/wineserver"
            wine_bin="$proton_dir/wine"
            if [ -z "''${WINEPREFIX:-}" ] || [ "$WINEPREFIX" = "$PWD/.local/wineprefix" ]; then
              export WINEPREFIX="$HOME/.local/share/Steam/steamapps/compatdata/2212436288/pfx"
            fi
            if command -v steam-run >/dev/null 2>&1; then
              use_steam_run=1
            fi
          else
            wine_bin="wine"
          fi

          export WINEDEBUG="''${WINEDEBUG:--all}"
          cd "$game_dir"
          if [ "$use_steam_run" -eq 1 ]; then
            exec steam-run "$wine_bin" "$game_dir/jsrf.exe" "$@"
          fi
          exec "$wine_bin" "$game_dir/jsrf.exe" "$@"
        '';
      };
    in
    {
      packages.${system}.default = runJet2;
      apps.${system}.default = {
        type = "app";
        program = "${runJet2}/bin/jet2-run";
      };

      devShells.${system}.default = pkgs.mkShell.override { stdenv = pkgs.llvmPackages.libcxxStdenv; } {
        packages = [
          pkgs.python3
          pkgs.llvmPackages.lld
          pkgs.llvmPackages.llvm
          pkgs.pkg-config
          pkgs.wineWow64Packages.stable
          pkgs.msitools
          pkgs.cabextract
          pkgs.p7zip
          pkgs.unzip
          pkgs.curl
          pkgs.git
          setupMsvc
        ];

        buildInputs = [
          pkgs.sdl3
          pkgs.vulkan-headers
          pkgs.vulkan-loader
          pkgs.openssl
          pkgs.directx-shader-compiler
        ];

        shellHook = ''
          mkdir -p .local
          ln -sfn "${pkgs.vulkan-headers}" .local/vulkan-headers
          ln -sfn "${dxc}" .local/dxc
          ln -sfn "${dlss}" .local/dlss
          if [ ! -d Jet2Decomp/src ]; then
            export JET2_DECOMP="${jet2-decomp}"
          fi
          export DXC_LIB_DIR="${pkgs.directx-shader-compiler}/lib"
          export GLIBC_INCLUDE_DIR="${pkgs.glibc.dev}/include"
          export LIBCXX_INCLUDE_DIR="${pkgs.llvmPackages.libcxx.dev}/include/c++/v1"
          export MSVC_WINE_DIR="$PWD/.local/msvc"
          export WINEPREFIX="$PWD/.local/wineprefix"
          export WINEDLLOVERRIDES="mscoree,mshtml="
          export WINEDEBUG="-all"
        '';
      };
    };
}
