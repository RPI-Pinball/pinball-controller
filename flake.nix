{
  description = "C++ dev environment with Skia";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/dd3cfcafd3168dacca0c76edcb40f60247041ade";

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
        pkgs.glfw3
        pkgs.libglvnd
        pkgs.mesa
        pkgs.wayland
        pkgs.gcc16
        pkgs.gnumake
        pkgs.bear
        pkgs.gdb
      ];
      shellHook = ''
        export SKIA_DIR="${pkgs.skia}"
        export SKIA_LIBS="-L${pkgs.skia}/lib -lskia"
        export SKIA_CFLAGS="-isystem ${pkgs.skia}/include/skia"

        export GLFW_DIR="${pkgs.glfw3}"
        export GLFW_LIBS="-L${pkgs.glfw3}/lib -lglfw"
        export GLFW_CFLAGS="-I${pkgs.glfw3.dev}/include"

        export __EGL_VENDOR_LIBRARY_FILENAMES=${pkgs.mesa}/share/glvnd/egl_vendor.d/50_mesa.json
        export LD_LIBRARY_PATH=${pkgs.libglvnd}/lib:${pkgs.mesa}/lib:${pkgs.wayland}/lib:$LD_LIBRARY_PATH
      '';
    };
  };
}
