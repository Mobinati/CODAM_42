import unittest

from src.json_prefix import check_json_prefix, parse_complete_json


class JsonPrefixTests(unittest.TestCase):
    def test_incomplete_object_is_a_possible_prefix(self):
        self.assertEqual(check_json_prefix('{"city":'), (True, False))

    def test_complete_json_is_recognised(self):
        self.assertEqual(check_json_prefix('{"city":"Paris"}'), (True, True))
        self.assertEqual(parse_complete_json('{"city":"Paris"}'), {"city": "Paris"})

    def test_invalid_json_is_rejected(self):
        self.assertEqual(check_json_prefix('{"city":,}'), (False, False))


if __name__ == "__main__":
    unittest.main()
