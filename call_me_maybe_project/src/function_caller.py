"""Prepare function schemas, validate calls and process all test prompts."""

from .constrained_decoder import ConstrainedDecoder
from .prompt_builder import build_prompt


def make_call_schema(functions: list[dict]) -> dict:
    """Create a JSON Schema for the model's {name, parameters} answer."""
    choices = []
    for function in functions:
        parameters = function.get("parameters", {"type": "object", "properties": {}})
        # If the dataset gives a properties-only dictionary, turn it into the
        # standard JSON Schema object format.
        if isinstance(parameters, dict) and "type" not in parameters:
            parameters = {"type": "object", "properties": parameters}
        if not isinstance(parameters, dict):
            parameters = {"type": "object", "properties": {}}
        if parameters.get("type") != "object":
            # Function arguments must be represented by an object in output.
            parameters = {"type": "object", "properties": parameters.get("properties", {})}
        choices.append({
            "type": "object",
            "properties": {
                "name": {"const": function["name"]},
                "parameters": parameters,
            },
            "required": ["name", "parameters"],
            "additionalProperties": False,
        })
    return {"oneOf": choices}


def _matches_schema(value: object, schema: dict) -> bool:
    """Check the JSON Schema features used by the subject's function files.

    This small validator keeps the project easy to install: it supports types,
    required keys, properties, enums, constants, minimums and extra-key rules.
    """
    if "const" in schema and value != schema["const"]:
        return False
    if "enum" in schema and value not in schema["enum"]:
        return False

    expected_type = schema.get("type")
    type_checks = {
        "object": lambda item: isinstance(item, dict),
        "array": lambda item: isinstance(item, list),
        "string": lambda item: isinstance(item, str),
        "integer": lambda item: isinstance(item, int) and not isinstance(item, bool),
        "number": lambda item: isinstance(item, (int, float)) and not isinstance(item, bool),
        "boolean": lambda item: isinstance(item, bool),
        "null": lambda item: item is None,
    }
    if expected_type in type_checks and not type_checks[expected_type](value):
        return False

    if isinstance(value, dict):
        required = schema.get("required", [])
        if any(key not in value for key in required):
            return False
        properties = schema.get("properties", {})
        if schema.get("additionalProperties") is False:
            if any(key not in properties for key in value):
                return False
        for key, item in value.items():
            if key in properties and not _matches_schema(item, properties[key]):
                return False

    if isinstance(value, list) and "items" in schema:
        if any(not _matches_schema(item, schema["items"]) for item in value):
            return False

    if isinstance(value, (int, float)) and not isinstance(value, bool):
        if "minimum" in schema and value < schema["minimum"]:
            return False
        if "maximum" in schema and value > schema["maximum"]:
            return False
    return True


def validate_call(call: object, schema: dict) -> bool:
    """Return True only when the generated object matches one schema option."""
    return any(_matches_schema(call, option) for option in schema.get("oneOf", []))


def run_one_prompt(model, decoder, prompt: str, functions: list[dict], schema: dict) -> dict:
    """Generate a call and attach the original prompt for the output file."""
    full_prompt = build_prompt(prompt, functions)
    call = decoder.generate_json(
        full_prompt,
        is_schema_valid=lambda value: validate_call(value, schema),
    )
    return {
        "prompt": prompt,
        "name": call["name"],
        "parameters": call["parameters"],
    }


def run_all(model, prompts: list[str], functions: list[dict], candidate_limit: int,
            max_new_tokens: int) -> list[dict]:
    """Run each prompt separately and return all function-calling results."""
    schema = make_call_schema(functions)
    decoder = ConstrainedDecoder(
        model,
        candidate_limit=candidate_limit,
        max_new_tokens=max_new_tokens,
    )
    results = []
    for number, prompt in enumerate(prompts, start=1):
        print(f"[{number}/{len(prompts)}] Processing: {prompt}")
        results.append(run_one_prompt(model, decoder, prompt, functions, schema))
    return results
