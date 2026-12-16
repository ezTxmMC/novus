block = "let value_0 = (alpha + 12345) * 67 - \"hello world\";\n" \
        "if (count >= 42 && ready != false) { total = total + 1; }\n" \
        "return compute(item_9, \"text_literal\", 98765);\n" \
        "// comment line with words 12345\n"
src = block * 25_000
bytes = src.to_slice
n = bytes.size
i = 0
ids = 0_i64
nums = 0_i64
strs = 0_i64
ops = 0_i64
while i < n
  c = bytes.unsafe_fetch(i)
  if c == 32_u8 || c == 9_u8 || c == 10_u8 || c == 13_u8
    i += 1
  elsif c == 47_u8 && i + 1 < n && bytes.unsafe_fetch(i + 1) == 47_u8
    i += 2
    while i < n && bytes.unsafe_fetch(i) != 10_u8
      i += 1
    end
  elsif c == 34_u8
    i += 1
    while i < n && bytes.unsafe_fetch(i) != 34_u8
      i += 1
    end
    i += 1 if i < n
    strs += 1
  elsif c >= 48_u8 && c <= 57_u8
    i += 1
    while i < n
      d = bytes.unsafe_fetch(i)
      if d >= 48_u8 && d <= 57_u8
        i += 1
      else
        break
      end
    end
    nums += 1
  elsif (c >= 65_u8 && c <= 90_u8) || (c >= 97_u8 && c <= 122_u8) || c == 95_u8
    i += 1
    while i < n
      d = bytes.unsafe_fetch(i)
      if (d >= 65_u8 && d <= 90_u8) || (d >= 97_u8 && d <= 122_u8) || (d >= 48_u8 && d <= 57_u8) || d == 95_u8
        i += 1
      else
        break
      end
    end
    ids += 1
  else
    ops += 1
    i += 1
  end
end
puts "#{ids} #{nums} #{strs} #{ops}"
