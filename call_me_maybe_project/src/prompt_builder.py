"""Build clear prompts that explain the available functions to the model."""

import json


def build_prompt(user_request: str, functions: list[dict]) -> str:
    """Ask for one function call in a small, predictable JSON format."""
    function_text = json.dumps(functions, ensure_ascii=False, indent=2)
    return f'''You are a function-calling assistant.
Choose the single best function for the user's request.
Return ONLY one JSON object. Do not use Markdown or add an explanation.
The JSON object must have exactly these two keys:
- "name": the exact name of the selected function
- "parameters": an object containing that function's arguments
Use the argument names and types from the function definition. Do not invent
arguments. If the request does not match any function, choose the closest one
only if it is genuinely relevant.

AVAILABLE FUNCTIONS:
{function_text}

USER REQUEST:
{user_request}

JSON ANSWER:
'''
