"""tools/idl/typemap.py: the composed 0.10.7 -> 0.11 map (#79, rc2)."""
import json
import unittest
from pathlib import Path

from tools.idl.parser import load_schema
from tools.idl.tables import build_enums, build_types
from tools.idl.typemap import compose

REPO = Path(__file__).resolve().parents[3]
TCN = REPO / "src" / "dds" / "tcn"
IDL = REPO / "tools" / "idl"
MAPS = [TCN / "type_map_0_11.json", TCN / "type_map_0_11_sqe.json", TCN / "type_map_0_11_streams.json"]
RENAMES = [IDL / "enum_renames_0_11.json", IDL / "enum_renames_0_11_sqe.json"]
COMPOSED = TCN / "type_map_0_11_composed.json"


def _load(p):
    return json.loads(p.read_text(encoding="utf-8"))


class ComposedMapTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        schema = load_schema(REPO / "src" / "dds")
        cls.final_enums = build_enums(schema, "0")
        cls.final_types = {t["name"] for t in build_types(schema, "0")["types"]}
        cls.old = _load(IDL / "schema_0_10_7.json")
        cls.doc = compose([_load(p) for p in MAPS], _load(IDL / "fields_0_11.json")["delete"],
                          [_load(p) for p in RENAMES], cls.old, cls.final_enums)
        cls.types = {t["old"]: t for t in cls.doc["types"]}
        cls.enumerators = {e["old"]: e["new"] for e in cls.doc["enumerators"]}

    # --- every row is true ---------------------------------------------------
    def test_every_old_name_existed_in_0_10_7(self):
        old_types = set(self.old["types"])
        self.assertEqual([t for t in self.types if t not in old_types], [])
        old_enumerators = {f"{e.rsplit('::', 1)[0]}::{x}" for e, xs in self.old["enums"].items() for x in xs}
        self.assertEqual([e for e in self.enumerators if e not in old_enumerators], [])

    def test_every_new_name_exists_now(self):
        self.assertEqual([t["new"] for t in self.doc["types"] if "new" in t and t["new"] not in self.final_types], [])
        final = {f"{e['name'].rsplit('::', 1)[0]}::{x['name']}" for e in self.final_enums["enums"]
                 for x in e["enumerators"]}
        self.assertEqual([n for n in self.enumerators.values() if n not in final], [])

    # --- the cases #79 named -------------------------------------------------
    def test_chained_moves_map_straight_to_the_final_name(self):
        self.assertEqual(self.types["tcnart_msgs::msg::SRNodeScope"]["new"], "tcn_types::msg::SRNodeScope")
        self.assertEqual(self.types["tcnart_msgs::rpc::SISTargetKind"]["new"], "tcn_types::msg::SISTargetKind")

    def test_moved_enums_list_their_enumerators(self):
        self.assertEqual(self.enumerators["tcnart_msgs::msg::MARKER_TYPE_ARUCO_MARKER"],
                         "tcn_types::msg::MARKER_TYPE_ARUCO_MARKER")

    def test_renamed_enumerators_of_moved_enums_compose(self):
        self.assertEqual(self.enumerators["tcnart_msgs::msg::SRG_SCOPE_LOCAL"], "tcn_types::msg::SR_NODE_SCOPE_LOCAL")
        self.assertEqual(self.enumerators["conversation_msgs::msg::ERROR_TIMEOUT"],
                         "conversation_msgs::msg::ERROR_CODE_TIMEOUT")

    # --- the review's findings ----------------------------------------------
    def test_plan_4_deletions_are_deleted(self):
        # Their 0.10.7 names; tcn_types::msg::Marker was tcnart_msgs::msg::Marker before plan 3 moved it.
        for name in ("tcnart_msgs::msg::Marker", "tcnart_msgs::msg::AudioAACProfile", "conversation_msgs::msg::ShmRef",
                     "conversation_msgs::msg::PayloadKind", "tcnart_msgs::msg::JointPoseAccuracy",
                     "pcpd_msgs::msg::CameraSensorTypesEnum"):
            self.assertIn(name, self.types, name)
            self.assertEqual(self.types[name]["status"], "deleted", name)
            self.assertNotIn("new", self.types[name], name)

    def test_reshaped_wins_over_moved(self):
        self.assertEqual(self.types["tcnart_msgs::msg::SRTransform"]["status"], "reshaped")
        self.assertEqual(self.types["tcnart_msgs::msg::SRTransform"]["new"], "sqe_msgs::msg::SRTransform")

    def test_srtransformtype_maps_its_real_0_10_7_enumerators(self):
        self.assertEqual(self.enumerators["tcnart_msgs::msg::SRG_TRANSFORM_POSE6D"],
                         "sqe_msgs::msg::SR_TRANSFORM_TYPE_POSE6D")
        self.assertEqual(self.enumerators["tcnart_msgs::msg::SRG_TRANSFORM_POINT2D"],
                         "sqe_msgs::msg::SR_TRANSFORM_TYPE_POINT2D")
        self.assertNotIn("tcnart_msgs::msg::SRG_TRANSFORM_POSE6D_COV", self.enumerators)  # gone in 0.11
        self.assertNotIn("tcnart_msgs::msg::SR_TRANSFORM_TYPE_POSE6D", self.enumerators)  # never existed

    def test_enumerators_new_in_0_11_have_no_row(self):
        self.assertNotIn("tcnart_msgs::rpc::PARAMETER_VALUE_TYPE_ENUM", self.enumerators)
        self.assertNotIn("tcnart_msgs::rpc::SIS_GRAPH_QUERY_KIND_MARKER", self.enumerators)

    def test_the_committed_file_is_current(self):
        self.assertEqual(_load(COMPOSED), json.loads(json.dumps(self.doc)),
                         "regenerate: python3 -I tools/idl_cli.py typemap --dds-root src/dds "
                         "--out src/dds/tcn/type_map_0_11_composed.json")


if __name__ == "__main__":
    unittest.main()
