"""XOS branding must not turn upstream attribution URLs into invented links."""
import unittest

from xos.branding import rebrand_text


class BrandingTests(unittest.TestCase):
    def test_product_names_and_paths(self):
        value = rebrand_text('text: "Impasto"; namespace: "impasto-bar"; IMPASTO_CAPTURE; ImpastoBlock')
        self.assertEqual(value, 'text: "XOS"; namespace: "xos-bar"; XOS_CAPTURE; XosBlock')

    def test_upstream_attribution_is_preserved(self):
        url = "https://github.com/andreumassanet/impasto"
        self.assertEqual(rebrand_text(f"// Original upstream: {url}"), f"// Original upstream: {url}")

    def test_rebranding_idempotent(self):
        value = rebrand_text("Impasto impasto IMPASTO ImpastoBlock")
        self.assertEqual(rebrand_text(value), value)


if __name__ == "__main__":
    unittest.main()
