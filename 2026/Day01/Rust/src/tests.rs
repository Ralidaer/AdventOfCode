use super::{FrequencyOrder, PuzzleError, count_ids, parse_input, rank_ids, top_three_product};

#[test]
fn counts_repeated_ids() {
    let ids = [57, 43, 57];
    let counts = count_ids(&ids);

    assert_eq!(counts.len(), 2);
    assert_eq!(counts.get(&57), Some(&2));
    assert_eq!(counts.get(&43), Some(&1));
    assert_eq!(counts.get(&99), None);
}

#[test]
fn ranks_by_frequency_then_id() {
    let ids = [57, 57, 57, 43, 43, 76, 76];
    let ranked = rank_ids(count_ids(&ids), FrequencyOrder::MostCommon);

    assert_eq!(ranked, vec![(57, 3), (43, 2), (76, 2)]);
}

#[test]
fn solves_example_most_common() {
    let ids = [
        57, 57, 55, 57, 76, 78, 57, 45, 43, 78, 43, 76, 43, 78, 57, 45, 57, 76, 43, 43, 76,
    ];

    let ranked = rank_ids(count_ids(&ids), FrequencyOrder::MostCommon);

    assert_eq!(top_three_product(&ranked), Ok(186_276));
}

#[test]
fn solves_example_least_common() {
    let ids = [
        57, 57, 55, 57, 76, 78, 57, 45, 43, 78, 43, 76, 43, 78, 57, 45, 57, 76, 43, 43, 76,
    ];

    let ranked = rank_ids(count_ids(&ids), FrequencyOrder::LeastCommon);

    assert_eq!(top_three_product(&ranked), Ok(193_050));
}

#[test]
fn parses_ids_skipping_blank_lines() {
    assert_eq!(parse_input("57\r\n\n43\n  \n76\n"), Ok(vec![57, 43, 76]));
}

#[test]
fn reports_invalid_ids_with_line_number() {
    assert_eq!(
        parse_input("57\n\n4x3\n"),
        Err(PuzzleError::InvalidId {
            line: 3,
            text: "4x3".to_string()
        })
    );
}

#[test]
fn reports_too_few_ids_and_overflow() {
    assert_eq!(
        top_three_product(&[(57, 2), (43, 1)]),
        Err(PuzzleError::TooFewIds)
    );
    let huge = [(2_000_000_000, 1), (2_000_000_000, 1), (3, 1)];
    assert_eq!(top_three_product(&huge), Err(PuzzleError::ProductOverflow));
}
