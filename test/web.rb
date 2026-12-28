# frozen_string_literal: true

# Run after rake web. Check the actual distributable without opening a USB port.
require "base64"
require "digest"
require "json"

page = File.read("build/web/index.html")
abort "Unexpanded template" if page.match?(/{{\w+}}/)
abort "External script" if page.match?(/<script[^>]+src=/i)

files = JSON.parse(File.read("build/flasher_args.json")).fetch("flash_files")
images = JSON.parse(page.match(/const images = (.+);$/)[1])
abort "Unexpected flash layout" unless images.map { |image| image.fetch("address") } == [0x2000, 0x8000, 0x10000]

images.each do |image|
  offset = format("0x%x", image.fetch("address"))
  path = File.join("build", files.fetch(offset))
  data = Base64.strict_decode64(image.fetch("data"))
  abort "Incorrect firmware at #{offset}" unless File.binread(path) == data
  abort "Incorrect digest for #{path}" unless Digest::SHA256.hexdigest(data) == image.fetch("sha256")
  if offset == "0x10000" && !ENV["RELEASE_TAG"]
    abort "Demo missing from firmware" unless data.include?(File.binread("storage/home/8enc.rb"))
  end
end

%w[LICENSE.md CREDITS.md].each do |name|
  path = ENV["RELEASE_TAG"] ? File.join("build", name) : name
  abort "Missing or outdated #{path}" unless page.include?(Base64.strict_encode64(File.binread(path)))
end
puts "Web installer matches the local build and bundled files."
