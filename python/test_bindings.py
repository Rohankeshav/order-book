"""Smoke test for the pybind11 module. Run with the build directory on PYTHONPATH."""

import os
import sys
import unittest

sys.path.insert(0, os.environ["ORDERBOOK_MODULE_DIR"])
import orderbook  # noqa: E402


class BindingTest(unittest.TestCase):
    def test_limit_orders_match_and_report_ticks(self):
        engine = orderbook.MatchingEngine()
        rested = engine.submit_limit(1, "S", 100, 10)
        self.assertTrue(rested["accepted"])
        self.assertEqual(rested["trades"], [])
        self.assertEqual(engine.best_ask(), 100)

        filled = engine.submit_limit(2, "B", 100, 4)
        self.assertEqual(len(filled["trades"]), 1)
        trade = filled["trades"][0]
        self.assertEqual(trade["price_ticks"], 100)
        self.assertEqual(trade["quantity"], 4)
        self.assertEqual(trade["aggressor_id"], 2)
        self.assertEqual(trade["resting_id"], 1)
        self.assertEqual(engine.best_ask(), 100)
        self.assertEqual(engine.order_count(), 1)

    def test_replay_sample(self):
        sample = os.environ["ORDERBOOK_SAMPLE"]
        result = orderbook.replay_file(sample)
        self.assertEqual(len(result["trades"]), 4)
        self.assertEqual(result["applied"], 7)
        self.assertEqual(result["rejected"], 2)
        self.assertEqual(result["trades"][0]["price_ticks"], 10000)


if __name__ == "__main__":
    unittest.main()
