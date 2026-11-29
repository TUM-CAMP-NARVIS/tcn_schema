// SPDX-License-Identifier: internal
//
// The session: presence before anything else, and a request type that cannot
// reach the wrong key or carry the wrong annotation.
//
// The generated message types are *defined by this test* (stub_msgs.h) rather
// than included, because the library only forward-declares them. That is the
// dependency-free claim, asserted by construction: if any of this needed a
// generated header, none of it would compile.
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "check.h"
#include "fake_transport.h"
#include "stub_msgs.h"
#include "tcn/sqe/session.h"

using namespace tcn::sqe;
using tcn::sqe::test::DeclaredThing;
using tcn::sqe::test::FakeTransport;
using tcn::sqe::test::StubCodec;

namespace rpc = ::sqe_msgs::rpc;

namespace {

using Session = SisSession<StubCodec>;

ClientId client() { return ClientId::parse("tcn/loc/pcpd/hl2-01").value(); }

}  // namespace

// ---------------------------------------------------------------------------
// Compile-time: a request goes to exactly one key, and only in its own mode
// ---------------------------------------------------------------------------

static_assert(RequestKey<rpc::SISJoinRequest>::suffix == keys::kJoin, "");
static_assert(RequestKey<rpc::SISLeaveRequest>::suffix == keys::kLeave, "");
static_assert(RequestKey<rpc::SISNodeUpdateRequest>::suffix == keys::kNodeUpdate, "");
static_assert(RequestKey<rpc::SISEdgeUpdateRequest>::suffix == keys::kEdgeUpdate, "");
static_assert(RequestKey<rpc::SISRelationStreamStartRequest>::mode == RequestMode::Query, "");

// Every mode, pinned, because a wrong one is silent on the wire: a `put` to a
// key that carries only a queryable reaches nothing at all and nothing reports
// it. `SISEdgeUpdateRequest` was registered as `Publish` until 2026-09-02 --
// correct when written, wrong from B47 onward -- so the value being right today
// is not evidence that it will stay right, and only an assertion per key makes a
// future change deliberate rather than accidental. B73 then moved four more.
static_assert(RequestKey<rpc::SISLeaveRequest>::mode       == RequestMode::Publish, "");
static_assert(RequestKey<rpc::SISRelationStreamStopRequest>::mode == RequestMode::Query, "");
// The one B47 moved.
static_assert(RequestKey<rpc::SISEdgeUpdateRequest>::mode  == RequestMode::Query, "");
// The four B73 moved. A put on any of these keys is ignored by the engine, so a
// `Publish` here would be a client that never joins and is told so by nothing
// but an engine log line.
static_assert(RequestKey<rpc::SISJoinRequest>::mode        == RequestMode::Query, "");
static_assert(RequestKey<rpc::SISNodeUpdateRequest>::mode  == RequestMode::Query, "");
static_assert(RequestKey<rpc::SISNodeRemoveRequest>::mode  == RequestMode::Query, "");
static_assert(RequestKey<rpc::SISEdgeRemoveRequest>::mode  == RequestMode::Query, "");
static_assert(RequestKey<rpc::SISNodeRemoveRequest>::suffix == keys::kNodeRemove, "");
static_assert(RequestKey<rpc::SISEdgeRemoveRequest>::suffix == keys::kEdgeRemove, "");

// And the reply each one is answered with, pinned the same way. The join has
// its own reply since 0.11 (#35 R5: it carries the engine's capabilities);
// every other write -- including the registry's -- answers SISMutationReply;
// each read has its own.
static_assert(std::is_void<RequestKey<rpc::SISLeaveRequest>::Reply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISJoinRequest>::Reply,       rpc::SISJoinReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISNodeUpdateRequest>::Reply, rpc::SISMutationReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISNodeRemoveRequest>::Reply, rpc::SISMutationReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISEdgeUpdateRequest>::Reply, rpc::SISMutationReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISEdgeRemoveRequest>::Reply, rpc::SISMutationReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISTargetMutationRequest>::Reply, rpc::SISMutationReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISRelationStreamStartRequest>::Reply,
                           rpc::SISRelationStreamReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISRelationStreamStopRequest>::Reply,
                           rpc::SISRelationStreamReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISGraphQueryRequest>::Reply,   rpc::SISGraphQueryReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISPatternQueryRequest>::Reply, rpc::SISPatternQueryReply>::value, "");
static_assert(std::is_same<RequestKey<rpc::SISTargetQueryRequest>::Reply,  rpc::SISTargetQueryReply>::value, "");

// The two reads and the registry write added in 0.9.0.
static_assert(RequestKey<rpc::SISPatternQueryRequest>::suffix == keys::kPatternQuery, "");
static_assert(RequestKey<rpc::SISTargetQueryRequest>::suffix == keys::kTargetQuery, "");
static_assert(RequestKey<rpc::SISTargetMutationRequest>::suffix == keys::kTargetUpdate, "");
static_assert(RequestKey<rpc::SISPatternQueryRequest>::mode == RequestMode::Query, "");
static_assert(RequestKey<rpc::SISTargetQueryRequest>::mode == RequestMode::Query, "");
static_assert(RequestKey<rpc::SISTargetMutationRequest>::mode == RequestMode::Query, "");

// The relation sample added in 0.10.6 (B93): a read with its own reply.
static_assert(RequestKey<rpc::SISRelationSampleRequest>::suffix == keys::kStreamSample, "");
static_assert(RequestKey<rpc::SISRelationSampleRequest>::mode == RequestMode::Query, "");
static_assert(std::is_same<RequestKey<rpc::SISRelationSampleRequest>::Reply,
                           rpc::SISRelationSampleReply>::value, "");
static_assert(RequestKey<rpc::SISRelationStreamStopRequest>::suffix == keys::kStreamStop, "");
static_assert(RequestKey<rpc::SISGraphQueryRequest>::suffix == keys::kGraphQuery, "");
// The read is answered. If this ever reads Publish again, `query_request` on it
// stops compiling and the only read the engine offers becomes unreachable from
// this library -- which is how it stayed unreachable until now.
static_assert(RequestKey<rpc::SISGraphQueryRequest>::mode == RequestMode::Query, "");

// One protocol floor (#35 R5, §6): the B-levels are gone, and the session
// layer speaks the same break the contract core does.
static_assert(kProtocolBreak == TCN_SQE_PROTOCOL_BREAK, "");

// ---------------------------------------------------------------------------
// B41: the token, and nothing before it
// ---------------------------------------------------------------------------

// Declaring the token IS the message. A client that publishes on
// `{client}/sis/alive` instead is invisible to the engine while looking,
// locally, like it announced itself -- so the test asserts both halves: the
// token is declared, and nothing was published.
TCN_SQE_TEST(opening_a_session_declares_a_liveliness_token_and_publishes_nothing)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    CHECK_INT_EQ(t.published.size(), 0);
    CHECK_INT_EQ(t.live_count(DeclaredThing::Token), 1);

    const DeclaredThing* d = t.find_declared("tcn/loc/pcpd/hl2-01/sis/alive");
    CHECK(d != nullptr);
    if (d) { CHECK(d->kind == DeclaredThing::Token); }
    CHECK(s.value().is_present());
}

// There is no session without a token, and therefore no code path in this
// library that speaks to the engine without one.
TCN_SQE_TEST(a_session_cannot_be_opened_without_a_token)
{
    FakeTransport t;
    t.token_fails = true;
    const Result<Session> s = Session::open(t, client());
    CHECK_ERR(s, Error::PresenceUnavailable);
    CHECK_INT_EQ(t.live_count(DeclaredThing::Token), 0);
}

TCN_SQE_TEST(closing_a_session_undeclares_its_token)
{
    FakeTransport t;
    {
        Result<Session> s = Session::open(t, client());
        CHECK_OK(s);
        CHECK_INT_EQ(t.live_count(DeclaredThing::Token), 1);
    }
    CHECK_INT_EQ(t.live_count(DeclaredThing::Token), 0);
    CHECK_INT_EQ(t.declared.size(), 1);   // undeclared, not re-declared
}

// Moving a session must not drop the token: the token's lifetime is the
// client's presence, not any particular object's address.
TCN_SQE_TEST(moving_a_session_carries_the_token_and_drops_it_once)
{
    FakeTransport t;
    {
        Result<Session> s = Session::open(t, client());
        CHECK_OK(s);
        if (!s) { return; }
        Session moved(std::move(s.value()));
        CHECK(moved.is_present());
        CHECK_INT_EQ(t.live_count(DeclaredThing::Token), 1);
    }
    CHECK_INT_EQ(t.live_count(DeclaredThing::Token), 0);
}

// ---------------------------------------------------------------------------
// The key and the annotation come from the type
// ---------------------------------------------------------------------------

// B2 and B3 together: the caller passes a type, so it cannot spell the key and
// cannot spell the annotation, and payload and annotation cannot disagree.
// Since B73 the leave is the only SIS request left to publish.
TCN_SQE_TEST(a_published_request_names_its_own_key_and_its_own_type)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISLeaveRequest leave;
    CHECK_OK(s.value().publish_request(leave));

    CHECK_INT_EQ(t.published.size(), 1);
    if (t.published.size() != 1) { return; }

    CHECK_STR_EQ(t.published[0].key, "tcn/loc/pcpd/hl2-01/sis/leave");
    CHECK_STR_EQ(t.published[0].encoding,
                 "application/cdr;sqe_msgs::rpc::SISLeaveRequest;tcn_schema=0.11");
    CHECK_INT_EQ(t.published[0].payload.size(), 4);
    CHECK_INT_EQ(t.queried.size(), 0);
}

// A publish that the transport refused is reported, not swallowed. It still
// means only "published" on success -- the daemon does not answer these (B27).
TCN_SQE_TEST(a_publish_reports_the_transports_refusal)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.publish_error = Error::TransportFailed;
    rpc::SISLeaveRequest leave;
    CHECK_ERR(s.value().publish_request(leave), Error::TransportFailed);
}

TCN_SQE_TEST(a_request_the_codec_cannot_encode_never_reaches_the_wire)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    StubCodec::encode_fails = true;
    rpc::SISLeaveRequest leave;
    CHECK_ERR(s.value().publish_request(leave), Error::EncodeFailed);
    rpc::SISJoinRequest join;
    rpc::SISJoinReply reply;
    CHECK_ERR(s.value().query_request(join, reply), Error::EncodeFailed);
    StubCodec::encode_fails = false;
    CHECK_INT_EQ(t.published.size(), 0);
    CHECK_INT_EQ(t.queried.size(), 0);
}

// ---------------------------------------------------------------------------
// The query path, and the reply's declared type
// ---------------------------------------------------------------------------

namespace {

QueryReply reply_bytes(const char* encoding)
{
    QueryReply r;
    r.encoding = encoding;
    r.payload = std::vector<std::uint8_t>{1, 2, 3, 4};
    return r;
}

QueryReply mutation_reply(std::uint8_t status, std::uint64_t epoch, const std::string& engine_id,
                          const char* encoding =
                              "application/cdr;sqe_msgs::rpc::SISMutationReply;tcn_schema=0.11")
{
    QueryReply r;
    r.encoding = encoding;
    r.payload = rpc::SISMutationReply::stub_encode(status, epoch, engine_id);
    return r;
}

QueryReply join_reply(std::uint8_t status, std::uint64_t epoch, const std::string& engine_id,
                      const char* encoding = "application/cdr;sqe_msgs::rpc::SISJoinReply;tcn_schema=0.11")
{
    QueryReply r;
    r.encoding = encoding;
    r.payload = rpc::SISJoinReply::stub_encode(status, epoch, engine_id);
    return r;
}

}  // namespace

// ---------------------------------------------------------------------------
// B73: every mutation is a query
// ---------------------------------------------------------------------------

// The join is the one that matters most. As a put it raced the first
// stream/start; as a query, ACCEPTED means stored and the start after it sees
// the fragment. The test asserts the whole round trip: the key, the
// annotation, that nothing was published, and that the reply handed back is
// the engine's -- including B74's engine id and epoch, which is how a client
// learns which liveliness token to watch.
TCN_SQE_TEST(a_join_goes_out_as_a_query_and_returns_the_decoded_reply)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(join_reply(1, 1762300800123ull, "lab1"));

    rpc::SISJoinRequest join;
    rpc::SISJoinReply reply;
    CHECK_OK(s.value().query_request(join, reply));

    CHECK_INT_EQ(t.published.size(), 0);
    CHECK_INT_EQ(t.queried.size(), 1);
    if (t.queried.empty()) { return; }
    CHECK_STR_EQ(t.queried[0].key, "tcn/loc/pcpd/hl2-01/sis/join");
    CHECK_STR_EQ(t.queried[0].encoding,
                 "application/cdr;sqe_msgs::rpc::SISJoinRequest;tcn_schema=0.11");
    CHECK_INT_EQ(t.queried[0].timeout_ms, kDefaultQueryTimeoutMs);

    const ReplyHeader h = reply_header(reply);
    CHECK(h.ok());
    CHECK_STR_EQ(h.engine_id, "lab1");
    CHECK(h.engine_epoch == 1762300800123ull);
}

// A refused join is still a successful *query*: the transport delivered an
// answer. The session hands it back undisturbed; `reply_header` reads it.
TCN_SQE_TEST(a_rejected_join_is_a_delivered_reply_not_a_transport_failure)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(join_reply(2, 42, "lab1"));
    rpc::SISJoinRequest join;
    rpc::SISJoinReply reply;
    CHECK_OK(s.value().query_request(join, reply));
    CHECK(reply_header(reply).status == ReplyStatus::Rejected);
    CHECK(!reply_header(reply).ok());
}

// The join is answered by SISJoinReply, and only by it. A SISMutationReply has
// the same leading header, so it would decode cleanly into the wrong struct --
// the annotation is what refuses it, before the decode.
TCN_SQE_TEST(a_join_is_answered_by_a_join_reply_and_not_by_a_mutation_reply)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISJoinRequest join;
    rpc::SISJoinReply reply;
    t.scripted_replies.push_back(join_reply(
        1, 7, "lab1", "application/cdr;sqe_msgs::rpc::SISMutationReply;tcn_schema=0.11"));
    CHECK_ERR(s.value().query_request(join, reply), Error::WrongDeclaredType);
    CHECK(reply_header(reply).engine_id.empty());   // not decoded

    t.scripted_replies.push_back(join_reply(1, 7, "lab1"));
    CHECK_OK(s.value().query_request(join, reply));
    CHECK_STR_EQ(reply_header(reply).engine_id, "lab1");
}

TCN_SQE_TEST(every_mutation_request_is_a_query_to_its_own_key)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    for (int i = 0; i < 5; ++i) { t.scripted_replies.push_back(mutation_reply(1, 7, "e")); }
    t.scripted_replies.push_back(join_reply(1, 7, "e"));

    rpc::SISMutationReply reply;
    rpc::SISNodeUpdateRequest node_update;
    rpc::SISNodeRemoveRequest node_remove;
    rpc::SISEdgeUpdateRequest edge_update;
    rpc::SISEdgeRemoveRequest edge_remove;
    rpc::SISTargetMutationRequest target_update;
    rpc::SISJoinRequest join;
    rpc::SISJoinReply joined;
    CHECK_OK(s.value().query_request(node_update, reply));
    CHECK_OK(s.value().query_request(node_remove, reply));
    CHECK_OK(s.value().query_request(edge_update, reply));
    CHECK_OK(s.value().query_request(edge_remove, reply));
    CHECK_OK(s.value().query_request(target_update, reply));
    CHECK_OK(s.value().query_request(join, joined));

    CHECK_INT_EQ(t.published.size(), 0);
    CHECK_INT_EQ(t.queried.size(), 6);
    if (t.queried.size() != 6) { return; }
    CHECK_STR_EQ(t.queried[0].key, "tcn/loc/pcpd/hl2-01/sis/node/update");
    CHECK_STR_EQ(t.queried[1].key, "tcn/loc/pcpd/hl2-01/sis/node/remove");
    CHECK_STR_EQ(t.queried[2].key, "tcn/loc/pcpd/hl2-01/sis/edge/update");
    CHECK_STR_EQ(t.queried[3].key, "tcn/loc/pcpd/hl2-01/sis/edge/remove");
    CHECK_STR_EQ(t.queried[4].key, "tcn/loc/pcpd/hl2-01/sis/target/update");
    CHECK_STR_EQ(t.queried[5].key, "tcn/loc/pcpd/hl2-01/sis/join");
    CHECK_STR_EQ(t.queried[4].encoding,
                 "application/cdr;sqe_msgs::rpc::SISTargetMutationRequest;tcn_schema=0.11");
}

// A mutation reply from an engine built against another tcn_schema minor is
// refused before it is decoded: SISMutationReply grew two fields in 0.9.0
// under an unchanged name, and that is exactly the change a name cannot carry.
// Since 0.11 (V1, §6) one that declares no version is refused as well.
TCN_SQE_TEST(a_reply_from_another_schema_minor_or_without_a_version_is_refused)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISNodeUpdateRequest update;
    rpc::SISMutationReply reply;

    t.scripted_replies.push_back(mutation_reply(
        1, 1, "e", "application/cdr;sqe_msgs::rpc::SISMutationReply;tcn_schema=0.8"));
    CHECK_ERR(s.value().query_request(update, reply), Error::SchemaVersionMismatch);
    CHECK(reply_header(reply).engine_id.empty());   // not decoded

    t.scripted_replies.push_back(mutation_reply(
        1, 1, "e", "application/cdr;sqe_msgs::rpc::SISMutationReply"));
    CHECK_ERR(s.value().query_request(update, reply), Error::MissingSchemaVersion);
    CHECK(reply_header(reply).engine_id.empty());   // not decoded

    t.scripted_replies.push_back(mutation_reply(1, 1, "e"));
    CHECK_OK(s.value().query_request(update, reply));
    CHECK(reply_header(reply).ok());
}

// The 0.9.0 reads: the pattern query (B63) and the registry read (B78), each to
// its own key and each with its own reply.
TCN_SQE_TEST(the_pattern_and_target_reads_go_to_their_own_keys)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(
        reply_bytes("application/cdr;sqe_msgs::rpc::SISPatternQueryReply;tcn_schema=0.11"));
    t.scripted_replies.push_back(
        reply_bytes("application/cdr;sqe_msgs::rpc::SISTargetQueryReply;tcn_schema=0.11"));

    rpc::SISPatternQueryRequest pattern;
    rpc::SISPatternQueryReply pattern_reply;
    CHECK_OK(s.value().query_request(pattern, pattern_reply));

    rpc::SISTargetQueryRequest target;
    rpc::SISTargetQueryReply target_reply;
    CHECK_OK(s.value().query_request(target, target_reply));

    CHECK_INT_EQ(t.queried.size(), 2);
    if (t.queried.size() != 2) { return; }
    CHECK_STR_EQ(t.queried[0].key, "tcn/loc/pcpd/hl2-01/sis/pattern/query");
    CHECK_STR_EQ(t.queried[0].encoding,
                 "application/cdr;sqe_msgs::rpc::SISPatternQueryRequest;tcn_schema=0.11");
    CHECK_STR_EQ(t.queried[1].key, "tcn/loc/pcpd/hl2-01/sis/target/query");
    CHECK_STR_EQ(t.queried[1].encoding,
                 "application/cdr;sqe_msgs::rpc::SISTargetQueryRequest;tcn_schema=0.11");

    // A graph reply is not a pattern reply, though both open with
    // SISGraphQueryStatus and either decodes from the other's bytes.
    t.scripted_replies.push_back(
        reply_bytes("application/cdr;sqe_msgs::rpc::SISGraphQueryReply;tcn_schema=0.11"));
    CHECK_ERR(s.value().query_request(pattern, pattern_reply), Error::WrongDeclaredType);
}

// 0.10.6 (B93): the relation sample goes to its own key, with its own reply.
TCN_SQE_TEST(the_relation_sample_goes_to_its_own_key)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(
        reply_bytes("application/cdr;sqe_msgs::rpc::SISRelationSampleReply;tcn_schema=0.11"));

    rpc::SISRelationSampleRequest sample;
    rpc::SISRelationSampleReply sample_reply;
    CHECK_OK(s.value().query_request(sample, sample_reply));

    CHECK_INT_EQ(t.queried.size(), 1);
    if (t.queried.empty()) { return; }
    CHECK_STR_EQ(t.queried[0].key, "tcn/loc/pcpd/hl2-01/sis/stream/sample");
    CHECK_STR_EQ(t.queried[0].encoding,
                 "application/cdr;sqe_msgs::rpc::SISRelationSampleRequest;tcn_schema=0.11");

    // A stream reply is not a sample reply.
    t.scripted_replies.push_back(
        reply_bytes("application/cdr;sqe_msgs::rpc::SISRelationStreamReply;tcn_schema=0.11"));
    CHECK_ERR(s.value().query_request(sample, sample_reply), Error::WrongDeclaredType);
}

TCN_SQE_TEST(a_query_goes_to_the_stream_key_with_a_timeout_above_the_engines_resolve_bound)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(reply_bytes("application/cdr;sqe_msgs::rpc::SISRelationStreamReply;tcn_schema=0.11"));

    rpc::SISRelationStreamStartRequest start;
    rpc::SISRelationStreamReply reply;
    CHECK_OK(s.value().query_request(start, reply));

    CHECK_INT_EQ(t.queried.size(), 1);
    if (t.queried.empty()) { return; }
    CHECK_STR_EQ(t.queried[0].key, "tcn/loc/pcpd/hl2-01/sis/stream/start");
    CHECK_STR_EQ(t.queried[0].encoding,
                 "application/cdr;sqe_msgs::rpc::SISRelationStreamStartRequest;tcn_schema=0.11");

    // The engine's resolve bound is 30 s. A 5 s timeout -- one consumer's
    // wrapper default -- gives up on a request the engine will still answer, by
    // which time it may have registered a stream and attached this client id to
    // it, leaving a stream the client holds no handle for.
    CHECK_INT_EQ(t.queried[0].timeout_ms, kDefaultQueryTimeoutMs);
    CHECK_MSG(kDefaultQueryTimeoutMs > 30000, "the query timeout is below the engine's resolve bound");
}

// B46, and the reason this registration was worth adding: the engine has
// answered reads since B46, and this library could not reach that key at all --
// no suffix, no RequestKey entry, so `query_request` on it did not compile. The
// test is the usage, not the constant: it asserts the key the read goes to and
// the type it is annotated with, which is the whole of what the contract owns.
TCN_SQE_TEST(the_graph_read_goes_to_its_own_key_and_names_its_own_type)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(reply_bytes("application/cdr;sqe_msgs::rpc::SISGraphQueryReply;tcn_schema=0.11"));

    rpc::SISGraphQueryRequest request;
    rpc::SISGraphQueryReply reply;
    CHECK_OK(s.value().query_request(request, reply));

    CHECK_INT_EQ(t.queried.size(), 1);
    if (t.queried.empty()) { return; }
    CHECK_STR_EQ(t.queried[0].key, "tcn/loc/pcpd/hl2-01/sis/graph/query");
    CHECK_STR_EQ(t.queried[0].encoding,
                 "application/cdr;sqe_msgs::rpc::SISGraphQueryRequest;tcn_schema=0.11");

    // A read is answered, so it must not have gone out as a publish -- the
    // failure that would leave a caller waiting on a key nothing replies to.
    CHECK_INT_EQ(t.published.size(), 0);
}

// CDR is not self-describing: a payload of the wrong type may decode into the
// reply struct cleanly and mean something else. Treating any `application/cdr`
// as acceptable -- which one consumer's wrapper does today -- cannot tell those
// two apart at all.
TCN_SQE_TEST(a_reply_that_declares_another_type_is_refused_before_it_is_decoded)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISRelationStreamStartRequest start;
    rpc::SISRelationStreamReply reply;

    t.scripted_replies.push_back(reply_bytes("application/cdr;sqe_msgs::rpc::SISJoinRequest;tcn_schema=0.11"));
    CHECK_ERR(s.value().query_request(start, reply), Error::WrongDeclaredType);

    // An unannotated CDR payload is refused too. The declaration is mandatory.
    t.scripted_replies.push_back(reply_bytes("application/cdr"));
    CHECK_ERR(s.value().query_request(start, reply), Error::MissingDeclaredType);

    // ... including when the adapter could not produce an encoding at all.
    t.scripted_replies.push_back(reply_bytes(""));
    CHECK_ERR(s.value().query_request(start, reply), Error::UnknownEncoding);
}

TCN_SQE_TEST(a_query_that_timed_out_reports_a_timeout_and_not_a_failure)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISRelationStreamStopRequest stop;
    rpc::SISRelationStreamReply reply;
    CHECK_ERR(s.value().query_request(stop, reply), Error::Timeout);   // no scripted reply
}

TCN_SQE_TEST(a_reply_of_the_right_type_that_will_not_decode_is_reported_as_such)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.scripted_replies.push_back(reply_bytes("application/cdr;sqe_msgs::rpc::SISRelationStreamReply;tcn_schema=0.11"));
    StubCodec::decode_fails = true;
    rpc::SISRelationStreamStartRequest start;
    rpc::SISRelationStreamReply reply;
    CHECK_ERR(s.value().query_request(start, reply), Error::DecodeFailed);
    StubCodec::decode_fails = false;
}

// ---------------------------------------------------------------------------
// Subscriptions
// ---------------------------------------------------------------------------

// The subscriber's lifetime is the `Declaration`'s. Without that, the last
// lease release stops the stream and leaves a subscriber alive on a key nothing
// publishes on any more.
TCN_SQE_TEST(a_subscription_lives_exactly_as_long_as_its_declaration)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    int samples = 0;
    {
        Result<Declaration> sub = s.value().subscribe(
            "sqe/eng/rel/h42/status", [&samples](const Sample&) { ++samples; });
        CHECK_OK(sub);
        CHECK_INT_EQ(t.live_count(DeclaredThing::Subscriber), 1);
        CHECK(t.deliver("sqe/eng/rel/h42/status", "application/cdr;x", "payload"));
        CHECK_INT_EQ(samples, 1);
    }
    CHECK_INT_EQ(t.live_count(DeclaredThing::Subscriber), 0);
    CHECK(!t.deliver("sqe/eng/rel/h42/status", "application/cdr;x", "payload"));
    CHECK_INT_EQ(samples, 1);
}

TCN_SQE_TEST(a_subscriber_the_transport_refused_is_not_reported_as_held)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    t.subscriber_fails = true;
    const Result<Declaration> sub = s.value().subscribe("sqe/eng/rel/h42/status", SampleFn());
    CHECK_ERR(sub, Error::TransportFailed);
    CHECK_INT_EQ(t.live_count(DeclaredThing::Subscriber), 0);
}

TCN_SQE_TEST(a_declaration_undeclares_at_most_once)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    Result<Declaration> sub = s.value().subscribe("k", SampleFn());
    CHECK_OK(sub);
    if (!sub) { return; }
    CHECK(sub.value().held());
    sub.value().undeclare();
    CHECK(!sub.value().held());
    sub.value().undeclare();
    CHECK_INT_EQ(t.live_count(DeclaredThing::Subscriber), 0);
}

// #73: a reply whose annotation says 0.11 but whose body is XCDR1 (a 0.10
// writer behind a 0.11 label) is another release, not a decode failure, and is
// refused before the codec sees it.
TCN_SQE_TEST(an_xcdr1_reply_body_is_a_version_mismatch_and_is_not_decoded)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISNodeUpdateRequest update;
    rpc::SISMutationReply reply;

    QueryReply old_body = mutation_reply(1, 1, "e");
    const std::uint8_t xcdr1_le[] = {0x00, 0x01, 0x00, 0x00};
    old_body.payload.insert(old_body.payload.begin(), xcdr1_le, xcdr1_le + 4);
    t.scripted_replies.push_back(old_body);
    CHECK_ERR(s.value().query_request(update, reply), Error::SchemaVersionMismatch);
    CHECK(reply_header(reply).engine_id.empty());   // not decoded
}

// #76: a reply whose top-level DHEADER promises more bytes than arrived is
// truncated, and is not handed to the codec (which would read it as empty).
TCN_SQE_TEST(a_reply_with_an_overrunning_dheader_is_truncated_and_not_decoded)
{
    FakeTransport t;
    Result<Session> s = Session::open(t, client());
    CHECK_OK(s);
    if (!s) { return; }

    rpc::SISNodeUpdateRequest update;
    rpc::SISMutationReply reply;

    QueryReply cut = mutation_reply(1, 1, "e");
    const std::uint8_t head[] = {0x00, 0x09, 0x00, 0x00, 0xff, 0x00, 0x00, 0x00};
    cut.payload.insert(cut.payload.begin(), head, head + 8);
    t.scripted_replies.push_back(cut);
    CHECK_ERR(s.value().query_request(update, reply), Error::Truncated);
    CHECK(reply_header(reply).engine_id.empty());   // not decoded
}
