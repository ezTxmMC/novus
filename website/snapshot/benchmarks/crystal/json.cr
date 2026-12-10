require "json"

struct Record
  include JSON::Serializable
  property id : Int32
  property name : String
  property score : Int32
  property active : Bool

  def initialize(@id, @name, @score, @active)
  end
end

items = Array(Record).new(20_000) do |i|
  Record.new(i, "user_#{i % 100}", (i * 17) % 1000, i % 2 == 0)
end
text = items.to_json
parsed = Array(Record).from_json(text)
sum = 0_i64
parsed.each do |r|
  sum += r.score if r.active
end
puts "#{parsed.size} #{sum}"
