// SPDX-License-Identifier: internal
//
// #81 (rc2): every union whose discriminator enum has UNKNOWN carries an explicit, empty UNKNOWN case first, so a
// default-constructed union reads UNKNOWN (E6), not its first real case -- a producer that forgets to set the case
// announces "unknown", not a video stream. The UNKNOWN case survives a round trip.
#include <cstdio>
#include <vector>

#include "cdr_util.h"

#include "pcpd_msgs/rpc/Parameters.h"
#include "pcpd_msgs/rpc/ParametersCdrAux.hpp"
#include "sqe_msgs/msg/Transforms.h"
#include "sqe_msgs/msg/TransformsCdrAux.hpp"
#include "sqe_msgs/rpc/Operator.h"
#include "sqe_msgs/rpc/OperatorCdrAux.hpp"
#include "sqe_msgs/rpc/Queries.h"
#include "sqe_msgs/rpc/QueriesCdrAux.hpp"
#include "sqe_msgs/rpc/Streams.h"
#include "sqe_msgs/rpc/StreamsCdrAux.hpp"
#include "sqe_msgs/rpc/Targets.h"
#include "sqe_msgs/rpc/TargetsCdrAux.hpp"
#include "tcn_types/msg/Camera.h"
#include "tcn_types/msg/CameraCdrAux.hpp"
#include "tcnart_msgs/msg/StreamDescriptor.h"
#include "tcnart_msgs/msg/StreamDescriptorCdrAux.hpp"

using tcn_test::Encoding;

template <typename U, typename E>
static void default_is_unknown(const char* name, E unknown)
{
    U u{};
    if (u._d() != unknown) std::fprintf(stderr, "%s: default discriminator is %d, not UNKNOWN\n", name, int(u._d()));
    CHECK(u._d() == unknown);
    std::vector<char> bytes;
    CHECK(tcn_test::encode(u, bytes, Encoding::XCDR2));
    CHECK(bytes.size() > 8);  // encapsulation, the union's DHEADER, the discriminator
    U back{};
    CHECK(tcn_test::decode(bytes, back));
    if (back._d() != unknown) std::fprintf(stderr, "%s: UNKNOWN did not survive the round trip\n", name);
    CHECK(back._d() == unknown);
}

int main()
{
    default_is_unknown<tcn_types::msg::CameraIntrinsics>("CameraIntrinsics",
                                                         tcn_types::msg::CAMERA_INTRINSICS_KIND_UNKNOWN);
    default_is_unknown<tcnart_msgs::msg::StreamInfo>("StreamInfo", tcnart_msgs::msg::STREAM_KIND_UNKNOWN);
    default_is_unknown<pcpd_msgs::rpc::ParameterValue>("ParameterValue",
                                                       pcpd_msgs::rpc::PARAMETER_VALUE_TYPE_UNKNOWN);
    default_is_unknown<sqe_msgs::msg::SRTransform>("SRTransform", sqe_msgs::msg::SR_TRANSFORM_TYPE_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SRStreamTrigger>("SRStreamTrigger",
                                                       sqe_msgs::rpc::SR_STREAM_TRIGGER_KIND_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SISPlanOp>("SISPlanOp", sqe_msgs::rpc::SIS_PLAN_OP_KIND_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SISGraphAnchor>("SISGraphAnchor", sqe_msgs::rpc::SIS_GRAPH_ANCHOR_KIND_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SISGraphQuery>("SISGraphQuery", sqe_msgs::rpc::SIS_GRAPH_QUERY_KIND_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SISOperatorMutation>("SISOperatorMutation",
                                                           sqe_msgs::rpc::SIS_OPERATOR_MUTATION_KIND_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SISExplainSubject>("SISExplainSubject",
                                                         sqe_msgs::rpc::SIS_EXPLAIN_KIND_UNKNOWN);
    default_is_unknown<sqe_msgs::rpc::SISTargetQuery>("SISTargetQuery", sqe_msgs::rpc::SIS_TARGET_QUERY_KIND_UNKNOWN);

    // #85: the MARKER case carries the exact key.
    sqe_msgs::rpc::SISMarkerKey key;
    key.marker_system("aruco:DICT_4X4_50");
    key.marker_domain("");
    key.marker_id(7);
    sqe_msgs::rpc::SISGraphQuery q;
    q.marker(key);
    CHECK(q._d() == sqe_msgs::rpc::SIS_GRAPH_QUERY_KIND_MARKER);
    std::vector<char> bytes;
    CHECK(tcn_test::encode(q, bytes, Encoding::XCDR2));
    sqe_msgs::rpc::SISGraphQuery back;
    CHECK(tcn_test::decode(bytes, back));
    CHECK(back._d() == sqe_msgs::rpc::SIS_GRAPH_QUERY_KIND_MARKER && back.marker().marker_id() == 7);
    return tcn_test_exit("union_defaults");
}
