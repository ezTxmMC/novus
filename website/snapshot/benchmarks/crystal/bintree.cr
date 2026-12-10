class Node
  getter left : Node?
  getter right : Node?

  def initialize(@left : Node? = nil, @right : Node? = nil)
  end
end

def make_tree(depth : Int32) : Node
  return Node.new if depth == 0
  Node.new(make_tree(depth - 1), make_tree(depth - 1))
end

def check_tree(n : Node) : Int64
  l = n.left
  r = n.right
  return 1_i64 if l.nil? || r.nil?
  1_i64 + check_tree(l) + check_tree(r)
end

max_depth = 15
total = check_tree(make_tree(max_depth + 1))
long_lived = make_tree(max_depth)
depth = 4
while depth <= max_depth
  iterations = 1 << (max_depth - depth + 4)
  check = 0_i64
  iterations.times { check += check_tree(make_tree(depth)) }
  total += check
  depth += 2
end
total += check_tree(long_lived)
puts total
