{ modulesPath, ... }:
{
  imports = [ (modulesPath + "/virtualisation/qemu-vm.nix") ];
  virtualisation = {
    memorySize = 4096;
    cores = 2;
    diskSize = 4096;
    graphics = true;
  };
  environment.sessionVariables = {
    LIBGL_ALWAYS_SOFTWARE = "1";
    WLR_RENDERER_ALLOW_SOFTWARE = "1";
  };
}
