*This project has been created as part of the 42 curriculum by <your_login>.*

# Call Me Maybe

## Description

This project introduces function calling with a small language model. The program reads a list of function definitions and a list of user requests. For each request, it asks the model to choose a function and produce its arguments.

The answer is generated one token at a time. The constrained decoder checks whether each candidate keeps the answer on a valid JSON path. A completed answer is also checked against a JSON Schema built from the function definitions. The final file contains only the requested `prompt`, `name`, and `parameters` fields.

**Important:** The two JSON files in `data/input/` are small examples so the project can be understood and tried. Replace them with the official `data.zip` files before evaluating the project.

## Instructions

### Requirements

- Python 3.10 or newer
- [uv](https://docs.astral.sh/uv/)
- Internet access the first time the Hugging Face model is downloaded
- Enough RAM/VRAM to load the selected model

### Install

From the project root:

```bash
uv sync
```

### Run

```bash
uv run python -m src
```

The default input files are:

- `data/input/functions_definition.json`
- `data/input/function_calling_tests.json`

The default output is:

- `data/output/function_calling_results.json`

You can choose other files and a different model:

```bash
uv run python -m src \
  --functions_definition data/input/functions_definition.json \
  --input data/input/function_calling_tests.json \
  --output data/output/function_calling_results.json \
  --model Qwen/Qwen3-0.6B
```

For slower machines, reduce the candidate search size; for more flexibility, increase it:

```bash
uv run python -m src --candidate-limit 128 --max-new-tokens 256
```

## How the algorithm works

1. **Read the files.** `file_handler.py` loads the available functions and user prompts.
2. **Build the prompt.** `prompt_builder.py` tells the model which functions exist and the exact JSON shape expected.
3. **Tokenize the prompt.** `Small_LLM_Model.encode()` converts it to token IDs.
4. **Get next-token scores.** `get_logits_from_input_ids()` returns one score for every vocabulary token.
5. **Constrain the next token.** `constrained_decoder.py` checks high-scoring candidates. A candidate is rejected if the decoded result cannot become valid JSON. A completed object must pass the function-call schema too.
6. **Repeat.** The chosen token is appended to the input and the model is queried again until a complete valid call is produced.
7. **Save results.** `file_handler.py` writes the result list as readable JSON.

This is constrained decoding rather than relying only on a sentence in the prompt: candidate tokens that break JSON syntax are not selected. The implementation uses a candidate limit to keep the search practical. Increasing `--candidate-limit` may help when the model's best valid token is not among the first candidates, but it also increases runtime.

## Project structure

```text
call_me_maybe_project/
├── src/
│   ├── __init__.py
│   ├── __main__.py
│   ├── file_handler.py
│   ├── prompt_builder.py
│   ├── json_prefix.py
│   ├── constrained_decoder.py
│   └── function_caller.py
├── llm_sdk/                  # SDK supplied with the subject
├── data/
│   ├── input/
│   │   ├── functions_definition.json
│   │   └── function_calling_tests.json
│   └── output/               # generated output; do not submit its contents
├── pyproject.toml
└── README.md
```

## Design decisions

- Each file has one main responsibility, so the project is easier to read and debug.
- The supplied `Small_LLM_Model` wrapper is used for model loading, encoding, decoding and logits.
- JSON prefix checking is implemented in a small parser so incomplete strings, escaped characters, nested objects and arrays can be handled without treating every incomplete prefix as an error.
- A small schema checker checks the completed function name and arguments against the definitions.
- The decoder uses greedy selection among the highest-scoring valid candidates. This keeps the code simple and deterministic.

## Performance analysis

The model is loaded once and reused for all test prompts. Each output token requires another model inference call. Candidate checking also decodes multiple candidate sequences, so a larger candidate limit is more accurate in some cases but slower. The default limit is 256 and can be adjusted from the command line. Actual runtime depends heavily on the selected model and hardware; measure it on the evaluation machine rather than assuming a fixed time.

## Challenges and limitations

- Token decoding can be expensive because each candidate sequence is checked.
- The candidate limit means the decoder may fail if no valid candidate appears in the inspected top candidates. Increase the limit if this happens.
- The final schema check guarantees that a returned result has the expected function name and parameter structure. The JSON-prefix parser checks JSON syntax during generation; it does not yet perform a full partial-schema analysis for every unfinished token prefix.
- The example input data is not a replacement for the official dataset.

## Testing strategy

- Try prompts that clearly match each available function.
- Try prompts with optional arguments and prompts that omit optional arguments.
- Check that every output item has exactly `prompt`, `name`, and `parameters`.
- Parse the output with Python's `json` module and validate each call against the corresponding function definition.
- Test malformed or missing input files to confirm that the program reports a useful error.

## Resources

- The project subject supplied for the 42 curriculum.
- The supplied `llm_sdk` package and its `Small_LLM_Model` wrapper.
- Python documentation: https://docs.python.org/3/
- JSON Schema overview: https://json-schema.org/learn
- Hugging Face Transformers documentation: https://huggingface.co/docs/transformers

AI assistance was used to help draft and explain parts of this implementation. The student must read, test, understand, and take responsibility for every submitted line, as required by the subject.
