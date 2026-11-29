"""tools/idl/typemap.py: the composed 0.10.7 -> 0.11 map (#79, rc2)."""
import json
import unittest
from pathlib import Path

from tools.idl.parser import load_schema
from tools.idl.tables import build_enums
from tools.idl.typemap import compose

REPO = Path(__file__).resolve().parents[3]
TCN = REPO / "src" / "dds" / "tcn"
MAPS = [TCN / "type_map_0_11.json", TCN / "type_map_0_11_sqe.json", TCN / "type_map_0_11_streams.json"]
RENAMES = [REPO / "tools" / "idl" / "enum_renames_0_11.json", REPO / "tools" / "idl" / "enum_renames_0_11_sqe.json"]
COMPOSED = TCN / "type_map_0_11_composed.json"


class ComposedMapTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        enums = build_enums(load_schema(REPO / "src" / "dds"), "0")
        cls.doc = compose([json.loads(p.read_text()) for p in MAPS],
                          [json.loads(p.read_text()) for p in RENAMES], enums)
        cls.types = {t["old"]: t for t in cls.doc["types"]}
        cls.enumerators = {e["old"]: e["new"] for e in cls.doc["enumerators"]}

    def test_chained_moves_map_straight_to_the_final_name(self):
        self.assertEqual(self.types["tcnart_msgs::msg::SRNodeScope"]["new"], "tcn_types::msg::SRNodeScope")
        self.assertEqual(self.types["tcnart_msgs::rpc::SISTargetKind"]["new"], "tcn_types::msg::SISTargetKind")
        self.assertEqual(self.types["tcnart_msgs::msg::SRNodeScope"]["status"], "moved")

    def test_moved_enums_list_their_enumerators(self):
        self.assertEqual(self.enumerators["tcnart_msgs::msg::MARKER_TYPE_ARUCO_MARKER"],
                         "tcn_types::msg::MARKER_TYPE_ARUCO_MARKER")

    def test_renamed_enumerators_of_moved_enums_compose(self):
        # SRNodeScope: tcnart_msgs (0.10.7) -> sqe_msgs (plan 3) -> tcn_types with SRG_SCOPE_* renamed (plan 5).
        self.assertEqual(self.enumerators["tcnart_msgs::msg::SRG_SCOPE_LOCAL"], "tcn_types::msg::SR_NODE_SCOPE_LOCAL")

    def test_renamed_enumerators_in_place(self):
        self.assertEqual(self.enumerators["conversation_msgs::msg::ERROR_TIMEOUT"],
                         "conversation_msgs::msg::ERROR_CODE_TIMEOUT")

    def test_deleted_types_say_so(self):
        self.assertEqual(self.types["device_hl2_msgs::msg::Hololens2ImuAccel"]["status"], "deleted")

    def test_the_committed_file_is_current(self):
        self.assertEqual(json.loads(COMPOSED.read_text()), json.loads(json.dumps(self.doc)),
                         "regenerate: python3 -I tools/idl_cli.py typemap --out src/dds/tcn/type_map_0_11_composed.json")


if __name__ == "__main__":
    unittest.main()
