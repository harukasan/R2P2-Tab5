# frozen_string_literal: true

require "base64"
require "digest"
require "json"
require "erb"

# Use Espressif's prebuilt ES module. The generated page needs no CDN or server.
def esptool_bundle
  require "open-uri"
  require "rubygems/package"
  require "zlib"
  version = "0.8.1"
  path = "build/esptool-js-#{version}.js"
  sha256 = "a19b9baeb7a29aeb497f60aa547c207a975d60d0f6360a3f1d5644d9beec14df"
  unless File.exist?(path)
    url = "https://registry.npmjs.org/esptool-js/-/esptool-js-#{version}.tgz"
    URI.open(url) do |io|
      Zlib::GzipReader.wrap(io) do |gzip|
        Gem::Package::TarReader.new(gzip) do |tar|
          tar.each do |entry|
            next unless entry.full_name == "package/bundle.js"
            File.binwrite(path, entry.read)
            break
          end
        end
      end
    end
  end
  bundle = File.binread(path)
  abort "Unexpected esptool-js bundle in #{path}" unless Digest::SHA256.hexdigest(bundle) == sha256
  Base64.strict_encode64(bundle)
end

FLASH_FILES = {
  0x2000 => "bootloader/bootloader.bin",
  0x8000 => "partition_table/partition-table.bin",
  0x10000 => "r2p2-tab5.bin"
}.freeze

def tab5_web_images
  abort "Run idf.py build first" unless File.file?("build/flasher_args.json")
  args = JSON.parse(File.read("build/flasher_args.json"))
  abort "Expected an ESP32-P4 build" unless args.dig("extra_esptool_args", "chip") == "esp32p4"
  # Limit even sector-rounded writes to the bootloader, partition table and app.
  limits = { 0x2000 => 0x8000, 0x8000 => 0x9000, 0x10000 => 0x810000 }
  files = args.fetch("flash_files").transform_keys { |key| Integer(key) }
  abort "Unexpected flash layout" unless files == FLASH_FILES
  limits.map do |address, limit|
    data = File.binread(File.join("build", files.fetch(address)))
    abort "Invalid image size at #{address}" unless data.bytesize.between?(1, limit - address)
    if address != 0x8000
      # ESP-IDF image header: magic, chip ID and maximum full chip revision.
      abort "Expected an ESP32-P4 rev 0/1 image" unless data.getbyte(0) == 0xe9 &&
        data.unpack1("@12v") == 18 && data.unpack1("@17v") == 199
    end
    if address == 0x10000
      abort "Missing 8Encoder demo" unless data.include?("/home/8enc.rb")
      unless ENV["RELEASE_TAG"] || data.include?(File.binread("storage/home/8enc.rb"))
        abort "Outdated 8Encoder demo. Run idf.py build again."
      end
    end
    { address: address, data: Base64.strict_encode64(data), sha256: Digest::SHA256.hexdigest(data) }
  end
end

desc "Package the ESP-IDF binaries and notices for a GitHub Release"
task :firmware do
  tab5_web_images
  sh "tar", "-czf", "build/r2p2-tab5-firmware.tar.gz", "LICENSE.md", "CREDITS.md",
     "-C", "build", "flasher_args.json", *FLASH_FILES.values
end

def build_installer(images, version)
  notices = ENV["RELEASE_TAG"] ? "build" : "."
  mkdir_p "build/web"
  values = {
    "module" => esptool_bundle,
    "images" => JSON.generate(images),
    "license" => Base64.strict_encode64(File.binread(File.join(notices, "LICENSE.md"))),
    "credits" => Base64.strict_encode64(File.binread(File.join(notices, "CREDITS.md"))),
    "build" => ERB::Util.html_escape(version),
    "style" => File.read("web/style.css"),
    "script" => File.read("web/installer.js")
  }
  page = File.read("web/index.html").gsub(/{{(\w+)}}/) { values.fetch(Regexp.last_match(1)) }
  File.write("build/web/index.html", page)
  puts "Open build/web/index.html in Chrome or Edge."
end

desc "Package the existing ESP-IDF build as a standalone Web Serial installer"
task :web do
  images = tab5_web_images
  build_installer(images, ENV.fetch("RELEASE_TAG", images.last[:sha256][0, 10]))
end

task "web:waiting" do
  build_installer([], "リリース待ち")
end
