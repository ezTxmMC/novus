require "digest/sha256"

zeros = 0
last = ""
50_000.times do |i|
  last = Digest::SHA256.hexdigest("novus-bench-message-#{i}")
  zeros += 1 if last.starts_with?('0')
end
puts "#{zeros} #{last[0, 16]}"
