"""Command-line entry point: uv run python -m src"""

import argparse
from pathlib import Path

from llm_sdk import Small_LLM_Model

from .file_handler import get_functions, get_prompt, read_json, write_json
from .function_caller import run_all


def parse_arguments():
    parser = argparse.ArgumentParser(
        description="Generate function calls with JSON constrained decoding."
    )
    parser.add_argument(
        "--functions_definition",
        default="data/input/functions_definition.json",
        help="Path to the JSON file containing function definitions.",
    )
    parser.add_argument(
        "--input",
        default="data/input/function_calling_tests.json",
        help="Path to the JSON file containing test prompts.",
    )
    parser.add_argument(
        "--output",
        default="data/output/function_calling_results.json",
        help="Where to save the generated function calls.",
    )
    parser.add_argument(
        "--model",
        default="Qwen/Qwen3-0.6B",
        help="Hugging Face model name (default: Qwen/Qwen3-0.6B).",
    )
    parser.add_argument("--candidate-limit", type=int, default=256)
    parser.add_argument("--max-new-tokens", type=int, default=256)
    return parser.parse_args()


def main():
    args = parse_arguments()

    # Load the two input files. These are supplied as part of the project data.
    function_data = read_json(args.functions_definition)
    test_data = read_json(args.input)
    functions = get_functions(function_data)
    if not isinstance(test_data, list):
        raise ValueError("The test input file must contain a JSON list.")
    prompts = [get_prompt(test_case) for test_case in test_data]

    print(f"Loading model: {args.model}")
    model = Small_LLM_Model(args.model)

    results = run_all(
        model=model,
        prompts=prompts,
        functions=functions,
        candidate_limit=args.candidate_limit,
        max_new_tokens=args.max_new_tokens,
    )
    write_json(args.output, results)
    print(f"Finished. Results saved to: {Path(args.output)}")


if __name__ == "__main__":
    main()
