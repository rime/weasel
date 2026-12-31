target("WeaselDeployer")
  set_kind("binary")
  add_files("./*.cpp")
  add_rules("add_rcfiles", "use_weaselconstants", "subcmd")
  add_links("imm32", "kernel32", "rime", "d2d1", "dwrite", "Shcore")
  add_deps("WeaselIPC", "RimeWithWeasel", "WeaselUI")
  add_files("$(projectdir)/PerMonitorHighDPIAware.manifest")
  add_ldflags("/DEBUG /OPT:ICF /LARGEADDRESSAWARE /ERRORREPORT:QUEUE")
  before_build(function(target)
    local target_dir = path.join(target:targetdir(), target:name())
    if not os.exists(target_dir) then
      os.mkdir(target_dir)
    end
    target:set("targetdir", target_dir)
  end)
  after_build(function(target)
    local outdir = "$(projectdir)/output"
    if is_arch("x86") then
      outdir = "$(projectdir)/output/Win32"
    elseif is_arch("arm64") then
      outdir = "$(projectdir)/output/ARM64"
    end
    os.mkdir(outdir)
    os.cp(path.join(target:targetdir(), "WeaselDeployer.exe"), outdir)
    os.cp(path.join(target:targetdir(), "WeaselDeployer.pdb"), outdir)
  end)
