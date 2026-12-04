{
  description = "MPD — Music Player Daemon";

  inputs = {
    nixpkgs.url = "nixpkgs";
  };

  outputs =
    { nixpkgs, ... }:
    let
      forAllSystems = nixpkgs.lib.genAttrs [
        "x86_64-linux" "aarch64-linux"
        "x86_64-darwin" "aarch64-darwin"
      ];
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
        in
        {
          default = pkgs.mkShell {
            name = "mpd-dev";
            stdenv = pkgs.clangStdenv;

            # Build tools
            nativeBuildInputs = with pkgs; [
              cmake
              ninja
              pkg-config
              gcc
              clang-tools
              gnumake
              python3
              just
              git
            ];

            # Core dependencies
            buildInputs = with pkgs; [
              # Required by CMake build system
              fmt
              curl
              expat
              flac
              lame
              libmpdclient
              libsndfile
              liburing
              libogg
              openssl
              opus
              pcre2
              sqlite
              libvorbis
              nlohmann_json

              # Optional / plugin dependencies
              zlib
              dbus
              libpulseaudio
              pipewire
              jack2
              libshout
              libnfs
              ffmpeg
              libcdio-paranoia
              chromaprint
              fluidsynth
              game-music-emu
              libmad
              mpg123
              wavpack
              soxr
              libsamplerate
              libopenmpt
              libmodplug
              libmikmod
              sidplayfp
              wildmidi
              faad2
              twolame
              shine
              libzip
              zziplib
              libgcrypt
              avahi
              icu
              udisks2
              glib
              gtest
              doxygen
              python3Packages.sphinx
              python3Packages.sphinx-rtd-theme
              groff
            ];

            # Environment variables
            CPPFLAGS = "-DGNU_SOURCE";
            shellHook = ''
              echo "🚀 MPD development shell (CMake build system)"
              echo "   Build: cmake -B build -G Ninja && ninja -C build"
            '';
          };
        });

      packages = forAllSystems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
          inherit (pkgs) lib;

          # Dependencies common to Linux and Windows builds
          commonBuildInputs = with pkgs; [
            fmt
            curl
            expat
            flac
            lame
            libmpdclient
            libsndfile
            libogg
            openssl
            opus
            pcre2
            sqlite
            libvorbis
            nlohmann_json
            zlib
            libshout
            libnfs
            ffmpeg
            chromaprint
            fluidsynth
            libmad
            mpg123
            wavpack
            soxr
            libsamplerate
            faad2
            twolame
            shine
            libzip
            zziplib
            libgcrypt
            icu
            gtest
          ];

          # Linux-specific dependencies (not available for Windows cross-build)
          linuxBuildInputs = with pkgs; [
            liburing
            dbus
            libpulseaudio
            pipewire
            jack2
            avahi
            udisks2
            glib
            game-music-emu
            libopenmpt
            libmodplug
            libmikmod
            sidplayfp
            wildmidi
            libcdio-paranoia
          ];
        in
        {
          default = pkgs.stdenv.mkDerivation {
            pname = "mpd";
            version = "0.26";

            src = ./.;

            nativeBuildInputs = with pkgs; [
              cmake
              ninja
              pkg-config
            ];

            buildInputs = commonBuildInputs ++ linuxBuildInputs;

            buildPhase = ''
              cmake -B build -G Ninja \
                -DCMAKE_BUILD_TYPE=Release \
                -DCMAKE_INSTALL_PREFIX=$out
              ninja -C build
            '';

            installPhase = ''
              ninja -C build install
            '';

            meta = {
              description = "Music Player Daemon";
              homepage = "https://www.musicpd.org";
              license = lib.licenses.gpl2Plus;
              platforms = lib.platforms.linux;
              maintainers = [ ];
            };
          };

        });
    };
}
