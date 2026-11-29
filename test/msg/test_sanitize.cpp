// SPDX-License-Identifier: internal
//
// The generated <pkg>/sanitize.h (#81, rc2): E6 for C++ readers. fast-cdr casts an int32 to an enum without a range
// check, so a value appended in a later 0.11.x arrives out of range; sanitize() maps it to UNKNOWN wherever it is --
// a member, a sequence element, a present optional, a nested struct, the selected union member -- and an unknown
// union discriminator to the union's UNKNOWN case.
#include <cstdio>
#include <vector>

#include "cdr_util.h"

#include "sqe_msgs/rpc/QueriesCdrAux.hpp"
#include "sqe_msgs/sanitize.h"
#include "tcnart_msgs/msg/PersonTrackingCdrAux.hpp"
#include "tcnart_msgs/msg/StreamDescriptorCdrAux.hpp"
#include "tcnart_msgs/sanitize.h"

namespace msg = tcnart_msgs::msg;
namespace rpc = sqe_msgs::rpc;
namespace smsg = sqe_msgs::msg;
using tcn::sanitize::known;
using tcn::sanitize::sanitize;

int main()
{
    // known(): exactly the enumerators.
    CHECK(known(msg::STREAM_KIND_UNKNOWN) && known(msg::STREAM_KIND_IMU));
    CHECK(!known(static_cast<msg::StreamKind>(9)) && !known(static_cast<msg::StreamKind>(-1)));

    // A member inside a sequence element.
    msg::PersonTrackingMessage pt;
    msg::Person p;
    p.state(static_cast<msg::PersonTrackState>(42));
    pt.persons().push_back(p);
    pt.persons().push_back(p);
    pt.persons()[1].state(msg::PERSON_TRACK_STATE_CONFIRMED);
    sanitize(pt);
    CHECK(pt.persons()[0].state() == msg::PERSON_TRACK_STATE_UNKNOWN);
    CHECK(pt.persons()[1].state() == msg::PERSON_TRACK_STATE_CONFIRMED);  // a known value is left alone

    // A sequence of enums, and a present optional enum, inside a union member (SEARCH -> SISGraphSearch -> filter).
    rpc::SISGraphSearch search;
    search.filter().timing().push_back(static_cast<smsg::SREdgeTiming>(77));
    search.filter().timing().push_back(smsg::SR_EDGE_TIMING_DYNAMIC);
    search.filter().marker_type(static_cast<tcn_types::msg::MarkerType>(99));
    rpc::SISGraphQuery q;
    q.search(search);
    sanitize(q);
    CHECK(q._d() == rpc::SIS_GRAPH_QUERY_KIND_SEARCH);
    CHECK(q.search().filter().timing()[0] == smsg::SR_EDGE_TIMING_UNKNOWN);
    CHECK(q.search().filter().timing()[1] == smsg::SR_EDGE_TIMING_DYNAMIC);
    CHECK(q.search().filter().marker_type().has_value());
    CHECK(*q.search().filter().marker_type() == tcn_types::msg::MARKER_TYPE_NONE);  // its first enumerator (E6)

    // An unknown union discriminator, as a newer writer's appended case arrives: it becomes the UNKNOWN case.
    msg::StreamInfo info;  // UNKNOWN case, Unset
    std::vector<char> bytes;
    CHECK(tcn_test::encode(info, bytes, tcn_test::Encoding::XCDR2));
    // 00 09 00 00 | DHEADER | discriminator (int32, little-endian) | ...
    CHECK(bytes.size() >= 12);
    bytes[8] = 0x63;  // 99: no StreamKind has it
    msg::StreamInfo decoded;
    const bool ok = tcn_test::decode(bytes, decoded);
    if (ok) {
        sanitize(decoded);
        CHECK(decoded._d() == msg::STREAM_KIND_UNKNOWN);
    } else {
        std::fprintf(stderr, "note: fast-cdr refuses an unknown discriminator at decode; nothing to sanitize\n");
    }
    return tcn_test_exit("sanitize");
}
