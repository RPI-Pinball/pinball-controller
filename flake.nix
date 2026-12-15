{
  description = "C++ dev environment with Skia";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/f1e5c356f35d07e7b71a6b5e6c9338e0b029e0c0";

  outputs = { self, nixpkgs }:
  let
    system = "x86_64-linux";
    pkgs = import nixpkgs {
      inherit system;
    };
  in {
    devShells.${system}.default = pkgs.mkShell {
      packages = [
        pkgs.skia
        pkgs.gcc16
        pkgs.gnumake
        pkgs.bear
        pkgs.gdb
      ];
      shellHook = ''
        export SKIA_DIR="${pkgs.skia}"
        export SKIA_LIBS="-L${pkgs.skia}/lib -lskia"
        export SKIA_CFLAGS="-I${pkgs.skia}/include/skia"
      '';
    };
  };
}
