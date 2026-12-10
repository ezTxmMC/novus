struct Node {
    left: Option<Box<Node>>,
    right: Option<Box<Node>>,
}

fn make_tree(depth: i32) -> Box<Node> {
    if depth == 0 {
        Box::new(Node { left: None, right: None })
    } else {
        Box::new(Node { left: Some(make_tree(depth - 1)), right: Some(make_tree(depth - 1)) })
    }
}

fn check_tree(n: &Node) -> i64 {
    match (&n.left, &n.right) {
        (Some(l), Some(r)) => 1 + check_tree(l) + check_tree(r),
        _ => 1,
    }
}

fn main() {
    let max_depth = 15;
    let mut total = check_tree(&make_tree(max_depth + 1));
    let long_lived = make_tree(max_depth);
    let mut depth = 4;
    while depth <= max_depth {
        let iterations = 1 << (max_depth - depth + 4);
        let mut check = 0;
        for _ in 0..iterations {
            check += check_tree(&make_tree(depth));
        }
        total += check;
        depth += 2;
    }
    total += check_tree(&long_lived);
    println!("{}", total);
}
