"""Functions for reading input files and saving the final results."""

import json
from pathlib import Path
from typing import Any


def read_json(path: str | Path) -> Any:
    """Read a JSON file and show a useful error if it is missing or invalid."""
    file_path = Path(path)
    if not file_path.exists():
        raise FileNotFoundError(f"Input file was not found: {file_path}")
    try:
        with file_path.open("r", encoding="utf-8") as file:
            return json.load(file)
    except json.JSONDecodeError as error:
        raise ValueError(f"Invalid JSON in {file_path}: {error}") from error


def write_json(path: str | Path, data: Any) -> None:
    """Save JSON with indentation so a person can read it easily."""
    file_path = Path(path)
    file_path.parent.mkdir(parents=True, exist_ok=True)
    with file_path.open("w", encoding="utf-8") as file:
        json.dump(data, file, indent=4, ensure_ascii=False)
        file.write("\n")


def get_functions(definition_data: Any) -> list[dict]:
    """Accept the common formats used for a list of function definitions."""
    if isinstance(definition_data, list):
        functions = definition_data
    elif isinstance(definition_data, dict):
        functions = definition_data.get("functions")
        if functions is None:
            # Some datasets store functions under a differently named key.
            functions = definition_data.get("tools")
    else:
        functions = None

    if not isinstance(functions, list):
        raise ValueError(
            "Function definitions must be a JSON list, or an object containing "
            "a 'functions' (or 'tools') list. Check the provided data file."
        )
    for item in functions:
        if not isinstance(item, dict) or not isinstance(item.get("name"), str):
            raise ValueError("Every function definition must be an object with a string 'name'.")
    return functions


def get_prompt(test_case: Any) -> str:
    """Extract a prompt from a test case while supporting simple input formats."""
    if isinstance(test_case, str):
        return test_case
    if isinstance(test_case, dict):
        for key in ("prompt", "query", "input", "text"):
            if isinstance(test_case.get(key), str):
                return test_case[key]
    raise ValueError(f"Cannot find a prompt string in test case: {test_case!r}")
