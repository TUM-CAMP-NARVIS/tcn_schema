"""tools/idl/sanitize.py: the generated E6 helpers (#81, rc2)."""
import unittest
from pathlib import Path

from tools.idl.parser import load_schema
from tools.idl.sanitize import generate
from tools.idl.tables import build_enums, build_types

REPO = Path(__file__).resolve().parents[3]


class SanitizeGenTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        schema = load_schema(REPO / "src" / "dds")
        cls.types = build_types(schema, "0")
        cls.enums = build_enums(schema, "0")

    def gen(self, pkg):
        return generate(self.types, self.enums, pkg)

    def test_one_known_per_enum_and_one_sanitize_per_aggregate(self):
        src = self.gen("tcnart_msgs")
        n_enums = sum(1 for e in self.enums["enums"] if e["package"] == "tcnart_msgs")
        n_aggr = sum(1 for t in self.types["types"]
                     if t["package"] == "tcnart_msgs" and t["kind"] in ("struct", "union"))
        self.assertEqual(src.count("inline bool known("), n_enums)
        self.assertEqual(src.count("inline void sanitize("), 2 * n_aggr)  # declaration + definition

    def test_known_is_a_range_check(self):
        src = self.gen("tcnart_msgs")
        self.assertIn("inline bool known(::tcnart_msgs::msg::StreamKind e) noexcept { "
                      "return static_cast<std::uint32_t>(e) < 9u; }", src)

    def test_an_enum_member_falls_back_to_its_first_enumerator(self):
        src = self.gen("tcnart_msgs")
        self.assertIn("if (!known(v.state())) { v.state() = ::tcnart_msgs::msg::PERSON_TRACK_STATE_UNKNOWN; }", src)

    def test_sequences_optionals_and_nested_structs_are_walked(self):
        src = self.gen("tcnart_msgs")
        self.assertIn("for (auto& e0 : v.persons()) { sanitize(e0); }", src)
        # A present optional of a struct type is sanitized.
        self.assertRegex(src, r"if \(v\.\w+\(\)\.has_value\(\)\) \{ sanitize\(v\.\w+\(\)\.value\(\)\); \}")

    def test_an_unknown_union_discriminator_becomes_the_unknown_case(self):
        src = self.gen("tcnart_msgs")
        self.assertIn("if (!known(v._d())) { v.unset(::tcn_types::msg::Unset()); return; }", src)
        self.assertIn("case ::tcnart_msgs::msg::STREAM_KIND_VIDEO: sanitize(v.video()); break;", src)

    def test_dependencies_are_included_and_ros_types_skipped(self):
        src = self.gen("tcnart_msgs")
        self.assertIn('#include "tcn_types/sanitize.h"', src)
        self.assertNotIn("std_msgs/sanitize.h", src)
        self.assertNotIn("sanitize(v.header().stamp", src)

    def test_every_tcn_package_generates(self):
        for pkg in ("tcn_types", "tcnart_msgs", "sqe_msgs", "pcpd_msgs", "conversation_msgs"):
            self.assertIn("namespace sanitize {", self.gen(pkg))

    def _synthetic(self, members, other_pkg_type=False):
        types = {"types": [{"name": "p::msg::S", "package": "p", "family": "tcn", "kind": "struct",
                            "file": "p/msg/S.idl", "members": members}]}
        if other_pkg_type:
            types["types"].append({"name": "q::msg::T", "package": "q", "family": "tcn", "kind": "struct",
                                   "file": "q/msg/T.idl", "members": []})
        enums = {"enums": [{"name": "p::msg::E", "package": "p", "family": "tcn", "kind": "enum",
                            "file": "p/msg/S.idl", "enumerators": [{"name": "E_UNKNOWN", "value": 0}]}]}
        return types, enums

    def test_an_optional_array_is_refused_rather_than_miscompiled(self):
        types, enums = self._synthetic([{"name": "x", "type": "p::msg::E", "optional": True, "array": [4]}])
        with self.assertRaises(ValueError):
            generate(types, enums, "p")

    def test_nested_sequences_include_the_innermost_package(self):
        types, enums = self._synthetic([{"name": "x", "type": "sequence<sequence<q::msg::T>>", "optional": False,
                                         "array": None}], other_pkg_type=True)
        src = generate(types, enums, "p")
        self.assertIn('#include "q/sanitize.h"', src)
        self.assertIn("for (auto& e0 : v.x()) { for (auto& e1 : e0) { sanitize(e1); } }", src)

    def test_ros_packages_are_refused(self):
        with self.assertRaises(ValueError):
            self.gen("std_msgs")


if __name__ == "__main__":
    unittest.main()
