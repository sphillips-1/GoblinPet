"""Keep the LCD-2 promotion dependency and King credential boundary explicit."""
from pathlib import Path
import re
import unittest


WORKFLOW = (Path(__file__).resolve().parents[1] / ".github/workflows/deploy.yml").read_text()


def job(name):
    match = re.search(rf"^  {re.escape(name)}:\n(.*?)(?=^  [\w-]+:|\Z)", WORKFLOW, re.M | re.S)
    if not match:
        raise AssertionError(f"Missing job {name}")
    return match.group(1)


class CanaryWorkflowTests(unittest.TestCase):
    def test_promotions_require_successful_canary(self):
        for pet in ("ant", "cat"):
            section = job(f"deploy-{pet}")
            self.assertIn("needs: [build, approve, king-canary]", section)
            self.assertNotIn("always()", section)
            self.assertNotIn("continue-on-error", section)
            self.assertNotIn("KING_OTA_KEY", section)

    def test_canary_is_read_only_and_bound_to_approval(self):
        section = job("king-canary")
        self.assertIn("needs: [build, approve]", section)
        self.assertIn("environment: goblin-king-ota", section)
        self.assertIn("GOBLIN_APPROVED_SHA: ${{ needs.approve.outputs.approved_sha }}", section)
        self.assertIn("GOBLIN_APPROVED_FINGERPRINT: ${{ needs.approve.outputs.approved_fingerprint }}", section)
        self.assertIn("scripts/goblin-king/release.py canary", section)
        self.assertNotIn("GOBLIN_ANT_OTA_KEY", section)
        self.assertNotIn("GOBLIN_CAT_OTA_KEY", section)
        self.assertNotIn("continue-on-error", section)


if __name__ == "__main__":
    unittest.main()
