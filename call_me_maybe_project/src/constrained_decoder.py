"""Token-by-token JSON constrained decoding.

At every generation step we inspect high-scoring next-token candidates. A token
is allowed only if decoding it would leave us with a possible JSON prefix.
When a candidate finishes the JSON object, it must also pass the supplied
schema validator. This prevents malformed JSON from being selected.

The SDK exposes decode(), so we use it to inspect candidate token sequences.
This is intentionally straightforward and easy to follow. It is not the
fastest possible tokenizer implementation; the candidate limit controls cost.
"""

from typing import Callable
from heapq import nlargest

from .json_prefix import check_json_prefix, parse_complete_json


class ConstrainedDecoder:
    def __init__(self, model, candidate_limit: int = 256, max_new_tokens: int = 256):
        self.model = model
        self.candidate_limit = candidate_limit
        self.max_new_tokens = max_new_tokens

    def generate_json(self, prompt: str, is_schema_valid: Callable[[object], bool]) -> dict:
        """Generate one JSON value, rejecting candidates that break JSON syntax."""
        # SDK encode() returns a 2-D tensor: [[token_id, token_id, ...]].
        input_tensor = self.model.encode(prompt)
        input_ids = input_tensor.tolist()[0]
        generated_ids: list[int] = []

        for _ in range(self.max_new_tokens):
            all_ids = input_ids + generated_ids
            logits = self.model.get_logits_from_input_ids(all_ids)

            # Try the highest-scoring tokens first (greedy constrained decoding).
            candidate_ids = nlargest(
                self.candidate_limit, range(len(logits)), key=lambda token_id: logits[token_id]
            )

            selected_token = None
            selected_text = None

            for token_id in candidate_ids:
                trial_ids = generated_ids + [token_id]
                # Decode the complete generated sequence. This avoids assuming
                # that isolated BPE token pieces always join in a simple way.
                trial_text = self.model.decode(trial_ids)
                possible, complete = check_json_prefix(trial_text)
                if not possible:
                    continue

                if complete:
                    value = parse_complete_json(trial_text)
                    if value is None or not is_schema_valid(value):
                        # A complete but incorrect object cannot be repaired by
                        # adding more JSON, so do not select its final token.
                        continue

                selected_token = token_id
                selected_text = trial_text
                break

            if selected_token is None:
                raise RuntimeError(
                    "No valid next token was found. Try increasing "
                    "--candidate-limit or check the model and input definitions."
                )

            generated_ids.append(selected_token)

            # Stop as soon as the complete JSON object passes the schema check.
            possible, complete = check_json_prefix(selected_text)
            if possible and complete:
                result = parse_complete_json(selected_text)
                if is_schema_valid(result):
                    return result

        raise RuntimeError(
            f"The model did not finish a valid JSON object in {self.max_new_tokens} tokens."
        )
