use super::{
    COLOR_COUNT, PuzzleError, RED, distance, max_total_distance, parse_program, total_distance,
};
use std::iter;

const EXAMPLE: &str = "roygbvroygbvroygbvroygbvroygbvroygbvroygbvroygbv\n";

#[test]
fn staying_on_a_color_takes_a_full_turn() {
    assert_eq!(distance(RED, RED), COLOR_COUNT);
    assert_eq!(distance(0, 1), 1);
    assert_eq!(distance(1, 0), 5);
}

#[test]
fn solves_example() {
    let program = parse_program(EXAMPLE).unwrap();

    assert_eq!(total_distance(&program), 53);
    assert_eq!(max_total_distance(&program), 283);
}

#[test]
fn rejects_invalid_input() {
    assert_eq!(parse_program(""), Err(PuzzleError::EmptyInput));
    assert_eq!(
        parse_program("rox\n"),
        Err(PuzzleError::InvalidColor {
            position: 3,
            color: 'x'
        })
    );
}

/// Longest walk from `current` over every order of the remaining colors.
fn brute_force_max(current: usize, remaining: &mut [usize; COLOR_COUNT]) -> usize {
    let mut best = 0;
    for color in 0..COLOR_COUNT {
        if remaining[color] > 0 {
            remaining[color] -= 1;
            best = best.max(distance(current, color) + brute_force_max(color, remaining));
            remaining[color] += 1;
        }
    }
    best
}

/// Calls `check` with every way of using each color at most `left` times in
/// total, starting from `color`.
fn for_each_color_counts(
    color: usize,
    left: usize,
    counts: &mut [usize; COLOR_COUNT],
    check: &mut impl FnMut(&[usize; COLOR_COUNT]),
) {
    if color == COLOR_COUNT {
        check(counts);
        return;
    }
    for count in 0..=left {
        counts[color] = count;
        for_each_color_counts(color + 1, left - count, counts, check);
    }
    counts[color] = 0;
}

#[test]
fn longest_walk_matches_brute_force() {
    // Part 2 only depends on how often each color occurs, so this covers every
    // program of up to six instructions.
    for_each_color_counts(0, 6, &mut [0; COLOR_COUNT], &mut |counts| {
        let program: Vec<usize> = (0..COLOR_COUNT)
            .flat_map(|color| iter::repeat_n(color, counts[color]))
            .collect();
        assert_eq!(
            max_total_distance(&program),
            brute_force_max(RED, &mut counts.clone()),
            "program {program:?}"
        );
    });
}
