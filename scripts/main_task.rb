# frozen_string_literal: true

# Embed the original Ruby source as data in the startup bytecode.
upstream, demo, output = ARGV
task = File.read(upstream)
hook = "  Shell.setup_system_files\n"
abort "Unexpected R2P2 startup sequence" unless task.scan(hook).size == 1

install = <<~RUBY
  unless File.exist?("/home/8enc.rb")
    begin
      source = #{File.binread(demo).dump}
      temp = "/etc/.tab5-8enc.tmp"
      if Shell.ensure_system_file(temp, source, CRC.crc32(source))
        File.rename(temp, "/home/8enc.rb")
      end
    rescue => e
      puts "Failed to install 8enc.rb: " + e.message
    end
  end
RUBY

File.write(output, task.sub(hook) { hook + install.gsub(/^/, "  ") })
