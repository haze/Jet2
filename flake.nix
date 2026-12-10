{
  description = "Jet2 (Jet Set Radio Future PC port) Linux build environment via msvc-wine";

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

      runJet2 = pkgs.writeShellApplication {
        name = "jet2-run";
        runtimeInputs = [ pkgs.wineWow64Packages.stable ];
        text = ''
          game_dir="''${JET2_GAME_DIR:-$HOME/Games/Jet2}"
          if [ ! -f "$game_dir/jsrf.exe" ] && [ -f "$PWD/jsrf.exe" ]; then
            game_dir="$PWD"
          fi
          if [ ! -f "$game_dir/jsrf.exe" ]; then
            echo "jsrf.exe not found in $game_dir (set JET2_GAME_DIR to override)" >&2
            exit 1
          fi

          proton_dir="$HOME/.local/share/Steam/steamapps/common/Proton - Experimental/files/bin"
          if [ -x "$proton_dir/wine" ]; then
            export PATH="$proton_dir:$PATH"
            export WINESERVER="$proton_dir/wineserver"
            wine_bin="$proton_dir/wine"
            if [ -z "''${WINEPREFIX:-}" ] || [ "$WINEPREFIX" = "$PWD/.local/wineprefix" ]; then
              export WINEPREFIX="$HOME/.local/share/Steam/steamapps/compatdata/2212436288/pfx"
            fi
          else
            wine_bin="wine"
          fi

          export DISPLAY="''${DISPLAY:-:0}"
          export WINEDEBUG="''${WINEDEBUG:--all}"
          cd "$game_dir"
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

      devShells.${system}.default = pkgs.mkShell {
        packages = [
          pkgs.python3
          pkgs.wineWow64Packages.stable
          pkgs.msitools
          pkgs.cabextract
          pkgs.p7zip
          pkgs.unzip
          pkgs.curl
          pkgs.git
          pkgs.llvmPackages.llvm
          setupMsvc
        ];

        shellHook = ''
          mkdir -p .local
          ln -sfn "${pkgs.vulkan-headers}" .local/vulkan-headers
          ln -sfn "${dxc}" .local/dxc
          ln -sfn "${dlss}" .local/dlss
          if [ ! -d Jet2Decomp/src ]; then
            export JET2_DECOMP="${jet2-decomp}"
          fi
          export MSVC_WINE_DIR="$PWD/.local/msvc"
          export WINEPREFIX="$PWD/.local/wineprefix"
          export WINEDLLOVERRIDES="mscoree,mshtml="
          export WINEDEBUG="-all"
        '';
      };
    };
}
