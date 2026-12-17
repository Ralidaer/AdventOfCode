use super::{ChristmasTreeMap, PuzzleError};

fn block_of_trees(width: usize, height: usize) -> String {
    format!("{}\n", "#".repeat(width)).repeat(height)
}

#[test]
fn counts_squares_in_blocks_of_trees() {
    // A block holds (width - s) * (height - s) boxes of size s; each box frames
    // one axis-aligned square and s squares in total.
    for (width, height, axis_aligned, any_rotation) in [
        (1, 1, 0, 0),
        (2, 2, 1, 1),
        (3, 3, 5, 6),
        (5, 5, 30, 50),
        (4, 3, 8, 10),
        (3, 4, 8, 10),
    ] {
        let map = ChristmasTreeMap::parse(&block_of_trees(width, height)).unwrap();

        assert_eq!(map.count_squares(), axis_aligned, "{width}x{height}");
        assert_eq!(
            map.count_squares_any_rotation(),
            any_rotation,
            "{width}x{height}"
        );
    }
}

#[test]
fn counts_rotated_squares() {
    let map = ChristmasTreeMap::parse(".#.\r\n#.#\r\n\r\n.#.\r\n").unwrap();

    assert_eq!(map.count_squares(), 0);
    assert_eq!(map.count_squares_any_rotation(), 1);
}

#[test]
fn rejects_malformed_maps() {
    assert_eq!(
        ChristmasTreeMap::parse("\n\n").err(),
        Some(PuzzleError::EmptyMap)
    );
    assert_eq!(
        ChristmasTreeMap::parse("##\n#\n").err(),
        Some(PuzzleError::RaggedRow { line: 2 })
    );
    assert_eq!(
        ChristmasTreeMap::parse("#.\n.x\n").err(),
        Some(PuzzleError::InvalidCell {
            line: 2,
            column: 2,
            cell: 'x'
        })
    );
}
