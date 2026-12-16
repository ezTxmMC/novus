def append_escaped(io : String::Builder, s : String)
  s.each_byte do |b|
    case b
    when 38_u8 then io << "&amp;"
    when 60_u8 then io << "&lt;"
    when 62_u8 then io << "&gt;"
    when 34_u8 then io << "&quot;"
    when 39_u8 then io << "&#39;"
    else            io.write_byte(b)
    end
  end
end

active = 0
doc = String.build(3_500_000) do |io|
  io << "<!doctype html><html><head><title>Dashboard</title></head><body><table><tbody>"
  25_000.times do |i|
    is_on = (i % 3 != 0)
    if is_on
      active += 1
      badge = "online"
      cls = "row active"
    else
      badge = "idle"
      cls = "row idle"
    end
    name = (i % 5 == 0) ? "Node ##{i} <prod & \"eu\">" : "Node ##{i} worker"
    score = (i * 17 + 23) % 1000
    io << "<tr class=\"" << cls << "\" data-id=\"" << i << "\"><td>"
    append_escaped(io, name)
    io << "</td><td><span class=\"badge\">" << badge << "</span></td><td>" << score << "</td></tr>"
  end
  io << "</tbody><tfoot><tr><td colspan=\"3\">Active: " << active << "</td></tr></tfoot></table></body></html>"
end
puts "#{doc.bytesize} #{active}"
