# frozen_string_literal: true

DEPENDENCIES = {
  "m5stack/M5GFX" => "7b6f7d104c910a924e679af249334c17f8d132c3",
  "m5stack/M5Unified" => "9aac9ffe76ad186583d9a155dc45bb98e551976c",
  "picoruby/R2P2-ESP32" => "1582232fef5d432fb05840335eb8784d42bd5a58"
}.freeze

def checkout_dependency(repo, revision)
  path = File.join("vendor", File.basename(repo))
  unless File.directory?(File.join(path, ".git"))
    sh "git", "init", "-q", path
    sh "git", "-C", path, "remote", "add", "origin", "https://github.com/#{repo}.git"
  end
  unless system("git", "-C", path, "cat-file", "-e", "#{revision}^{commit}", err: File::NULL)
    sh "git", "-C", path, "fetch", "--depth=1", "origin", revision
  end
  sh "git", "-C", path, "checkout", "-q", "--detach", revision
end

def apply_patch_once(directory, name)
  patch = File.join(__dir__, "scripts", name)
  unless system("git", "-C", directory, "apply", "--reverse", "--check", patch, err: File::NULL)
    sh "git", "-C", directory, "apply", patch
  end
end

desc "Fetch the Tab5 dependencies and apply the PicoRuby console patch"
task :setup do
  Dir.chdir(__dir__) do
    DEPENDENCIES.each { |repo, revision| checkout_dependency(repo, revision) }
    apply_patch_once("vendor/R2P2-ESP32", "main-task.patch")
    sh "git", "-C", "vendor/R2P2-ESP32", "submodule", "update", "--init", "--depth=1"
  end

  Dir.chdir(File.join(__dir__, "vendor/R2P2-ESP32/components/picoruby-esp32/picoruby")) do
    # Only Mbed TLS is needed from the Pico SDK.
    sdk = "mrbgems/picoruby-r2p2/lib/pico-sdk"
    sh "git", "submodule", "update", "--init", "--recursive", "--depth=1", "--jobs", "6",
       "--", "mrbgems", ":!mrbgems/picoruby-r2p2"
    sh "git", "submodule", "update", "--init", "--depth=1", sdk
    sh "git", "-C", sdk, "submodule", "update", "--init", "--depth=1", "lib/mbedtls"

    # The cross build creates the host mrbc before compiling main_task.rb.
    mkdir_p "bin"
    unless File.exist?("bin/mrbc") || File.symlink?("bin/mrbc")
      ln_s "../build/mrbc/default/bin/mrbc", "bin/mrbc"
    end

    apply_patch_once(".", "console.patch")
  end
end
