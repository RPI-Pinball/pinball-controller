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
        pkgs.vulkan-loader
        pkgs.vulkan-headers
        pkgs.vulkan-validation-layers
        pkgs.vulkan-tools-lunarg
        pkgs.vk-bootstrap
        pkgs.mesa
        pkgs.gcc16
        pkgs.gnumake
        pkgs.bear
        pkgs.gdb
      ];
      shellHook = ''
        export SKIA_DIR="${pkgs.skia}"
        export SKIA_LIBS="-L${pkgs.skia}/lib -lskia"
        export SKIA_CFLAGS="-I${pkgs.skia}/include/skia"

        export GLFW_DIR="${pkgs.glfw3}"
        export GLFW_LIBS="-L${pkgs.glfw3}/lib -lglfw"
        export GLFW_CFLAGS="-I${pkgs.glfw3.dev}/include"

        export VULKAN_LIBS="-L{pkgs.vulkan-loader}/lib -lvulkan"
        export VULKAN_CFLAGS="-I${pkgs.vulkan-headers}/include"

        export VK_BOOTSTRAP_LIBS="-L${pkgs.vk-bootstrap}/lib -lvk-bootstrap"
        export VK_BOOTSTRAP_CFLAGS="-I${pkgs.vk-bootstrap}/include"

        export VK_DRIVER_FILES=$(ls ${pkgs.mesa}/share/vulkan/icd.d/*.json | tr '\n' ':')
        export LD_LIBRARY_PATH=${pkgs.vulkan-loader}/lib:$LD_LIBRARY_PATH

        export VK_LAYER_PATH=$VK_LAYER_PATH:${pkgs.vulkan-tools-lunarg}/share/vulkan/explicit_layer.d
      '';
    };
  };
}
