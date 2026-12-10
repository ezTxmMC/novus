require "html"

doc = String.build(50_000 * 80) do |io|
  50_000.times do |i|
    title = (i % 4 == 0) ? "Item ##{i} <tag & \"quote\" 'single'>" : "Item ##{i} plain text"
    io << "<article data-id=\"" << i << "\"><h2>"
    HTML.escape(title, io)
    io << "</h2></article>"
  end
end
puts doc.bytesize
