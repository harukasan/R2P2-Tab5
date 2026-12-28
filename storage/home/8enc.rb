# M5Stack Unit 8Encoder (U153) on Tab5 Port A. Run ./8enc.rb in R2P2.
require "i2c"

class EncoderPanel
  def initialize
    @bus = I2C.new(unit: "ESP32_I2C0", sda_pin: 53, scl_pin: 54,
                   frequency: 100_000, timeout: 50)
    @addr = 0x41
  end

  def byte(reg)
    @bus.read(@addr, 1, reg).getbyte(0)
  end

  def count(ch)
    # FW 1 expects one channel per transaction. Counters are signed LE32.
    b = @bus.read(@addr, 4, ch * 4)
    high = b.getbyte(3)
    high -= 256 if high >= 128
    (high << 24) + (b.getbyte(2) << 16) + (b.getbyte(1) << 8) + b.getbyte(0)
  end

  def connect
    version = byte(0xfe)
    raise IOError, "Unexpected address register" unless byte(0xff) == @addr
    print "\e[2J\e[H\e[96mM5Stack  8ENCODER\e[0m    PORT A    0x41    FW #{version}\n"
    print "\n  KNOB           COUNT       BUTTON\n"
    print "\e[15;1HTurn or press a knob.  q: quit"
    @counts = []
    @buttons = []
    @switch = nil
    @tick = 0
  end

  def update
    8.times do |ch|
      value = count(ch)
      button = byte(0x50 + ch)
      if @counts[ch] != value || @buttons[ch] != button
        state = button == 0 ? "\e[93mDOWN\e[0m" : "up  "
        print "\e[#{ch + 4};1H    #{ch + 1}     #{value.to_s.rjust(12)}       #{state}"
        @counts[ch] = value
        @buttons[ch] = button
      end
    end
    sw = byte(0x60)
    if sw != @switch
      print "\e[13;1H  SWITCH    #{sw}"
      @switch = sw
    end
    if @tick % 20 == 0
      print "\e[1;49H\e[92mLIVE #{@tick / 20 % 2 == 0 ? '*' : ' '}\e[0m"
    end
    @tick += 1
  end

  def run
    print "\e[?25l"
    online = false
    loop do
      key = STDIN.read_nonblock(1)
      break if key == "q" || key == "Q" || key == "\x03"
      begin
        connect unless online
        online = true
        update
        sleep_ms 40
      rescue IOError => e
        online = false
        print "\e[2J\e[H8ENCODER  PORT A  0x41  -  #{e.message}\n"
        print "Check the cable. Retrying...  q: quit"
        sleep_ms 800
      end
    end
  ensure
    print "\e[0m\e[?25h\e[17;1H\e[0J"
  end
end

EncoderPanel.new.run
