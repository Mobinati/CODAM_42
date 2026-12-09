"""Small JSON-prefix checker used by constrained decoding.

It answers one question: could this text become a valid JSON document if
more characters were added? It deliberately does not use regular expressions
for the whole document because JSON strings, escapes and nested values need
stateful parsing.
"""

import json


class _Incomplete(Exception):
    """The text ended while a valid JSON value was still being written."""


class _Invalid(Exception):
    """The text cannot become valid JSON by adding more characters."""


class _Parser:
    def __init__(self, text: str):
        self.text = text
        self.pos = 0

    def _space(self):
        while self.pos < len(self.text) and self.text[self.pos] in " \t\r\n":
            self.pos += 1

    def _peek(self):
        if self.pos >= len(self.text):
            raise _Incomplete
        return self.text[self.pos]

    def _take(self, expected: str):
        if self._peek() != expected:
            raise _Invalid
        self.pos += 1

    def parse_string(self):
        self._take('"')
        while True:
            char = self._peek()
            self.pos += 1
            if char == '"':
                return
            if ord(char) < 0x20:
                raise _Invalid
            if char == "\\":
                escaped = self._peek()
                self.pos += 1
                if escaped in '"\\/bfnrt':
                    continue
                if escaped == "u":
                    for _ in range(4):
                        digit = self._peek()
                        if digit not in "0123456789abcdefABCDEF":
                            raise _Invalid
                        self.pos += 1
                else:
                    raise _Invalid

    def parse_number(self):
        start = self.pos
        if self._peek() == "-":
            self.pos += 1
            if self.pos == len(self.text):
                raise _Incomplete
        char = self._peek()
        if char == "0":
            self.pos += 1
            if self.pos < len(self.text) and self.text[self.pos].isdigit():
                raise _Invalid
        elif char in "123456789":
            while self.pos < len(self.text) and self.text[self.pos].isdigit():
                self.pos += 1
        else:
            raise _Invalid
        if self.pos < len(self.text) and self.text[self.pos] == ".":
            self.pos += 1
            if self.pos == len(self.text):
                raise _Incomplete
            if not self.text[self.pos].isdigit():
                raise _Invalid
            while self.pos < len(self.text) and self.text[self.pos].isdigit():
                self.pos += 1
        if self.pos < len(self.text) and self.text[self.pos] in "eE":
            self.pos += 1
            if self.pos < len(self.text) and self.text[self.pos] in "+-":
                self.pos += 1
            if self.pos == len(self.text):
                raise _Incomplete
            if not self.text[self.pos].isdigit():
                raise _Invalid
            while self.pos < len(self.text) and self.text[self.pos].isdigit():
                self.pos += 1
        if self.pos == start:
            raise _Invalid

    def parse_literal(self, word: str):
        for expected in word:
            if self._peek() != expected:
                raise _Invalid
            self.pos += 1

    def parse_value(self):
        self._space()
        char = self._peek()
        if char == '"':
            self.parse_string()
        elif char == "{":
            self.parse_object()
        elif char == "[":
            self.parse_array()
        elif char == "t":
            self.parse_literal("true")
        elif char == "f":
            self.parse_literal("false")
        elif char == "n":
            self.parse_literal("null")
        elif char == "-" or char.isdigit():
            self.parse_number()
        else:
            raise _Invalid

    def parse_object(self):
        self._take("{")
        self._space()
        if self.pos < len(self.text) and self.text[self.pos] == "}":
            self.pos += 1
            return
        self.parse_string()
        self._space()
        self._take(":")
        self.parse_value()
        while True:
            self._space()
            char = self._peek()
            if char == "}":
                self.pos += 1
                return
            self._take(",")
            self._space()
            self.parse_string()
            self._space()
            self._take(":")
            self.parse_value()

    def parse_array(self):
        self._take("[")
        self._space()
        if self.pos < len(self.text) and self.text[self.pos] == "]":
            self.pos += 1
            return
        self.parse_value()
        while True:
            self._space()
            char = self._peek()
            if char == "]":
                self.pos += 1
                return
            self._take(",")
            self.parse_value()


def check_json_prefix(text: str) -> tuple[bool, bool]:
    """Return (is_possible_prefix, is_complete_json_document)."""
    parser = _Parser(text)
    try:
        parser._space()
        parser.parse_value()
        parser._space()
        if parser.pos == len(text):
            return True, True
        return False, False  # JSON cannot have extra non-space text after its value.
    except _Incomplete:
        return True, False
    except _Invalid:
        return False, False


def parse_complete_json(text: str):
    """Return a Python value only when text is one complete JSON document."""
    possible, complete = check_json_prefix(text)
    if not possible or not complete:
        return None
    try:
        return json.loads(text)
    except json.JSONDecodeError:
        return None
