use std::env;
use std::error::Error;
use std::fmt;
use std::fs;
use std::iter;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

/// The color wheel in the order the pointer moves around it.
const COLORS: &str = "roygbv";
const COLOR_COUNT: usize = COLORS.len();
/// The pointer starts on red.
const RED: usize = 0;

#[derive(Debug, PartialEq, Eq)]
enum PuzzleError {
    EmptyInput,
    InvalidColor { position: usize, color: char },
}

impl fmt::Display for PuzzleError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::EmptyInput => write!(f, "Input file is empty"),
            Self::InvalidColor { position, color } => write!(
                f,
                "Program contains an invalid color '{color}' at position {position}"
            ),
        }
    }
}

impl Error for PuzzleError {}

/// The program is the first line of the input; every instruction becomes the
/// position of its color on the wheel.
fn parse_program(input: &str) -> Result<Vec<usize>, PuzzleError> {
    let line = input.lines().next().ok_or(PuzzleError::EmptyInput)?;
    line.trim()
        .chars()
        .enumerate()
        .map(|(index, color)| {
            COLORS.find(color).ok_or(PuzzleError::InvalidColor {
                position: index + 1,
                color,
            })
        })
        .collect()
}

/// Steps forward around the color wheel; staying on the same color takes a
/// full turn.
const fn distance(from: usize, to: usize) -> usize {
    match (to + COLOR_COUNT - from) % COLOR_COUNT {
        0 => COLOR_COUNT,
        steps => steps,
    }
}

/// The pointer starts on red and moves to every color of the program in turn.
fn total_distance(program: &[usize]) -> usize {
    iter::once(RED)
        .chain(program.iter().copied())
        .zip(program)
        .map(|(from, &to)| distance(from, to))
        .sum()
}

/// Longest walk over all orders of the program. On the unrolled wheel a walk
/// from red ends at the position of its last color plus a full turn for every
/// step that does not move further along the wheel (staying on a color is a
/// full turn too). Every color but red lies further along than red, so unless
/// the program is all red, at least one step is not a full turn. The longest
/// walk takes all reds first, jumps once to the furthest color present and
/// then visits the colors in descending order: every other step is a full
/// turn and the walk ends on the color closest after red.
fn max_total_distance(program: &[usize]) -> usize {
    let full_turns = COLOR_COUNT * program.len();
    program
        .iter()
        .copied()
        .filter(|&color| color != RED)
        .min()
        .map_or(full_turns, |last| full_turns - COLOR_COUNT + last)
}

fn run(path: &Path) -> Result<(), Box<dyn Error>> {
    let input = fs::read_to_string(path)
        .map_err(|error| format!("Could not read input file {}: {error}", path.display()))?;
    let program = parse_program(&input)?;

    println!("Part 1 - {}", total_distance(&program));
    println!("Part 2 - {}", max_total_distance(&program));
    Ok(())
}

fn main() -> ExitCode {
    println!("AoC 2026 - Day 2");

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
