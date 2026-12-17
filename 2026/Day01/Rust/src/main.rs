use std::collections::HashMap;
use std::env;
use std::error::Error;
use std::fmt;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

#[derive(Debug, PartialEq, Eq)]
enum PuzzleError {
    InvalidId { line: usize, text: String },
    TooFewIds,
    ProductOverflow,
}

impl fmt::Display for PuzzleError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::InvalidId { line, text } => write!(f, "Invalid ID on line {line}: '{text}'"),
            Self::TooFewIds => write!(f, "Required at least three different IDs"),
            Self::ProductOverflow => write!(f, "Product of the IDs does not fit in 64 bits"),
        }
    }
}

impl Error for PuzzleError {}

/// One ID per line; blank lines are ignored.
fn parse_input(input: &str) -> Result<Vec<i32>, PuzzleError> {
    input
        .lines()
        .enumerate()
        .map(|(index, line)| (index + 1, line.trim()))
        .filter(|(_, text)| !text.is_empty())
        .map(|(line, text)| {
            text.parse().map_err(|_| PuzzleError::InvalidId {
                line,
                text: text.to_string(),
            })
        })
        .collect()
}

fn read_input(path: &Path) -> Result<Vec<i32>, Box<dyn Error>> {
    let input = fs::read_to_string(path)
        .map_err(|error| format!("Could not read input file {}: {error}", path.display()))?;
    Ok(parse_input(&input)?)
}

fn count_ids(ids: &[i32]) -> HashMap<i32, usize> {
    let mut counts: HashMap<i32, usize> = HashMap::new();
    for &id in ids {
        *counts.entry(id).or_default() += 1;
    }
    counts
}

#[derive(Clone, Copy)]
enum FrequencyOrder {
    MostCommon,
    LeastCommon,
}

/// IDs with equal frequency are ranked by value, so the result never depends
/// on the iteration order of the hash map.
fn rank_ids(counts: HashMap<i32, usize>, order: FrequencyOrder) -> Vec<(i32, usize)> {
    let mut ranked: Vec<(i32, usize)> = counts.into_iter().collect();
    ranked.sort_unstable_by(|a, b| {
        let frequency_order = match order {
            FrequencyOrder::MostCommon => b.1.cmp(&a.1),
            FrequencyOrder::LeastCommon => a.1.cmp(&b.1),
        };

        frequency_order.then_with(|| a.0.cmp(&b.0))
    });
    ranked
}

fn top_three_product(ranked: &[(i32, usize)]) -> Result<i64, PuzzleError> {
    const TOP_N: usize = 3;
    ranked
        .get(..TOP_N)
        .ok_or(PuzzleError::TooFewIds)?
        .iter()
        .try_fold(1_i64, |product, &(id, _)| {
            product.checked_mul(i64::from(id))
        })
        .ok_or(PuzzleError::ProductOverflow)
}

fn multiplication_result(ids: &[i32], order: FrequencyOrder) -> Result<i64, PuzzleError> {
    top_three_product(&rank_ids(count_ids(ids), order))
}

fn run(path: &Path) -> Result<(), Box<dyn Error>> {
    let ids = read_input(path)?;

    println!(
        "Part 1 - {}",
        multiplication_result(&ids, FrequencyOrder::MostCommon)?
    );
    println!(
        "Part 2 - {}",
        multiplication_result(&ids, FrequencyOrder::LeastCommon)?
    );
    Ok(())
}

fn main() -> ExitCode {
    println!("AoC 2026 - Day 1");

    let path = env::args_os()
        .nth(1)
        .map_or_else(|| PathBuf::from("../input.txt"), PathBuf::from);
    if let Err(error) = run(&path) {
        eprintln!("Error: {error}");
        return ExitCode::FAILURE;
    }
    ExitCode::SUCCESS
}

#[cfg(test)]
mod tests;
