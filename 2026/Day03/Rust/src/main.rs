use std::env;
use std::error::Error;
use std::fmt;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::ExitCode;

#[derive(Debug, PartialEq, Eq)]
enum PuzzleError {
    EmptyMap,
    RaggedRow {
        line: usize,
    },
    InvalidCell {
        line: usize,
        column: usize,
        cell: char,
    },
}

impl fmt::Display for PuzzleError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::EmptyMap => write!(f, "Map is empty"),
            Self::RaggedRow { line } => {
                write!(f, "Map rows have different lengths (line {line})")
            }
            Self::InvalidCell { line, column, cell } => {
                write!(f, "Invalid cell '{cell}' on line {line}, column {column}")
            }
        }
    }
}

impl Error for PuzzleError {}

/// Trees (`#`) and empty cells (`.`), stored row by row.
struct ChristmasTreeMap {
    width: usize,
    height: usize,
    trees: Vec<bool>,
}

impl ChristmasTreeMap {
    /// Blank lines are ignored; all other rows must be equally long.
    fn parse(input: &str) -> Result<Self, PuzzleError> {
        let mut map = Self {
            width: 0,
            height: 0,
            trees: Vec::new(),
        };
        for (index, row) in input.lines().enumerate() {
            if row.is_empty() {
                continue;
            }
            let line = index + 1;
            for (column, cell) in row.chars().enumerate() {
                map.trees.push(match cell {
                    '#' => true,
                    '.' => false,
                    _ => {
                        return Err(PuzzleError::InvalidCell {
                            line,
                            column: column + 1,
                            cell,
                        });
                    }
                });
            }
            map.height += 1;
            if map.height == 1 {
                map.width = map.trees.len();
            } else if map.trees.len() != map.width * map.height {
                return Err(PuzzleError::RaggedRow { line });
            }
        }
        if map.height == 0 {
            return Err(PuzzleError::EmptyMap);
        }
        Ok(map)
    }

    fn is_tree(&self, x: usize, y: usize) -> bool {
        x < self.width && y < self.height && self.trees[y * self.width + x]
    }

    fn tree_positions(&self) -> impl Iterator<Item = (usize, usize)> {
        self.trees
            .iter()
            .enumerate()
            .filter(|&(_, &tree)| tree)
            .map(|(index, _)| (index % self.width, index / self.width))
    }

    /// Squares with sides parallel to the edges of the map.
    fn count_squares(&self) -> usize {
        self.tree_positions()
            .map(|(x, y)| {
                (1..(self.width - x).min(self.height - y))
                    .filter(|&side| {
                        self.is_tree(x + side, y)
                            && self.is_tree(x, y + side)
                            && self.is_tree(x + side, y + side)
                    })
                    .count()
            })
            .sum()
    }

    /// Every pair of trees is tried as a diagonal of a square, so each square
    /// is found twice. The other two corners of a square are integral exactly
    /// when the corners of its diagonal have the same parity of x + y, so only
    /// such pairs are tried.
    fn count_squares_any_rotation(&self) -> usize {
        let mut trees_by_parity: [Vec<(usize, usize)>; 2] = Default::default();
        for (x, y) in self.tree_positions() {
            trees_by_parity[(x + y) % 2].push((x, y));
        }

        let mut diagonals = 0;
        for trees in &trees_by_parity {
            for (index, &first) in trees.iter().enumerate() {
                diagonals += trees[index + 1..]
                    .iter()
                    .filter(|&&second| self.completes_square(first, second))
                    .count();
            }
        }
        diagonals / 2
    }

    /// Whether the other two corners of the square with the diagonal
    /// (x1, y1)-(x2, y2) are trees. They lie at
    /// ((x1 + x2 + y1 - y2) / 2, (y1 + y2 + x2 - x1) / 2) and
    /// ((x1 + x2 + y2 - y1) / 2, (y1 + y2 + x1 - x2) / 2);
    /// corners left of or above the map are not trees.
    fn completes_square(&self, (x1, y1): (usize, usize), (x2, y2): (usize, usize)) -> bool {
        let is_tree = |x: Option<usize>, y: Option<usize>| {
            x.zip(y).is_some_and(|(x, y)| self.is_tree(x / 2, y / 2))
        };
        is_tree(
            (x1 + x2 + y1).checked_sub(y2),
            (y1 + y2 + x2).checked_sub(x1),
        ) && is_tree(
            (x1 + x2 + y2).checked_sub(y1),
            (y1 + y2 + x1).checked_sub(x2),
        )
    }
}

fn run(path: &Path) -> Result<(), Box<dyn Error>> {
    let input = fs::read_to_string(path)
        .map_err(|error| format!("Could not read input file {}: {error}", path.display()))?;
    let map = ChristmasTreeMap::parse(&input)?;

    println!("Part 1 - {}", map.count_squares());
    println!("Part 2 - {}", map.count_squares_any_rotation());
    Ok(())
}

fn main() -> ExitCode {
    println!("AoC 2026 - Day 3");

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
