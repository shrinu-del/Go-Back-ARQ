#include <omnetpp.h>
#include <vector>
#include <cstring>

using namespace omnetpp;

namespace {
    constexpr int MOD = 8;   // seq numbers 0 1 2 3 4 5 6 7

    enum MsgKinds {
        MK_SEND_EVENT = 100,
        MK_TIMEOUT_EVENT,
        MK_QUERY_REQUEST,
        MK_QUERY_REPLY,
        MK_DATA,
        MK_RR
    };
}

class Txc1 : public cSimpleModule
{
  private:
    bool isSenderNode;
    int windowSize;
    int ackAfterN;
    double sendRate;
    double sendInterval;
    double timeout;
    double errorRate;

    // TIC
    int sendBase;
    int nextSeq;
    std::vector<cMessage*> outstanding;
    cMessage *sendEvent;
    cMessage *timeoutEvent;

    // TOC
    int expectedSeq;
    int recvCount;

    cQueue recvBuffer;

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual void finish() override;

    int outstandingCount() const;
    bool shouldDropNow();

    cMessage *QueryRequest();
    cMessage *QueryReply(int W);
    cMessage *makeData(int seq);
    cMessage *makeRR(int ack);

    void handleSenderSelfMessage(cMessage *msg);
    void handleSenderIncoming(cMessage *msg);
    void handleReceiverIncoming(cMessage *msg);
    void processOneBufferedData();
};

Define_Module(Txc1);

cMessage *Txc1::QueryRequest()
{
    cMessage *m = new cMessage("query_request");
    m->setKind(MK_QUERY_REQUEST);
    return m;
}

int Txc1::outstandingCount() const
{
    return (nextSeq - sendBase + MOD) % MOD;
}

bool Txc1::shouldDropNow()
{
    double r = uniform(0, 1);
    EV << "dropTest r=" << r << " errorRate=" << errorRate << "\n";
    return r < errorRate;
}

cMessage *Txc1::QueryReply(int W)
{
    cMessage *m = new cMessage("query_reply");
    m->setKind(MK_QUERY_REPLY);
    m->addPar("W") = W;
    return m;
}

cMessage *Txc1::makeData(int seq)
{
    cMessage *m = new cMessage("DATA");
    m->setKind(MK_DATA);
    m->addPar("seq") = seq;
    return m;
}

cMessage *Txc1::makeRR(int ack)
{
    cMessage *m = new cMessage("RR");
    m->setKind(MK_RR);
    m->addPar("ack") = ack;
    return m;
}

void Txc1::initialize()
{
    isSenderNode = par("isSenderNode");
    windowSize = par("windowSize");
    ackAfterN  = par("ackAfterN");
    sendRate   = par("sendRate");
    timeout    = par("timeout");
    errorRate  = par("errorRate");

    sendInterval = (sendRate > 0) ? (1.0 / sendRate) : 0;

    sendBase = 0;
    nextSeq = 0;
    expectedSeq = 0;
    recvCount = 0;

    outstanding.assign(MOD, nullptr);

    sendEvent = new cMessage("sendEvent");
    sendEvent->setKind(MK_SEND_EVENT);

    timeoutEvent = new cMessage("timeoutEvent");
    timeoutEvent->setKind(MK_TIMEOUT_EVENT);

    recvBuffer.setName("recvBuffer");

    if (isSenderNode) {
        send(QueryRequest(), "out");
    }
}

void Txc1::handleMessage(cMessage *msg)
{
    if (isSenderNode) {
        if (msg->isSelfMessage()) {
            handleSenderSelfMessage(msg);
            return;
        } else {
            handleSenderIncoming(msg);
            return;
        }
    } else {
        handleReceiverIncoming(msg);
        return;
    }
}

//Sender logic
void Txc1::handleSenderSelfMessage(cMessage *msg)
{
    if (msg == sendEvent) {
        if (outstandingCount() < windowSize) {
            cMessage *pkt = makeData(nextSeq);

            EV << "TIC: Send DATA seq=" << nextSeq
               << " (sendbase=" << sendBase << ", nextSeq=" << nextSeq << ")\n";
            delete outstanding[nextSeq];
            outstanding[nextSeq] = pkt->dup();

            send(pkt, "out");

            if (sendBase == nextSeq && !timeoutEvent->isScheduled())
                scheduleAt(simTime() + timeout, timeoutEvent);

            nextSeq = (nextSeq + 1) % MOD;
        } else {
            EV << "TIC: Window full, waiting for RR...\n";
        }

        if (sendInterval > 0)
            scheduleAt(simTime() + sendInterval, sendEvent);

        return;
    }

    if (msg == timeoutEvent) {
        EV << "TIC: TIMEOUT! Retransmit from seq=" << sendBase << "\n";

        int s = sendBase;
        while (s != nextSeq) {
            if (outstanding[s] != nullptr) {
                cMessage *re = outstanding[s]->dup();
                re->setKind(MK_DATA);
                EV << "TIC: Retransmit DATA seq=" << s << "\n";
                send(re, "out");
            }
            s = (s + 1) % MOD;
        }

        scheduleAt(simTime() + timeout, timeoutEvent);
        return;
    }

    delete msg;
}

void Txc1::handleSenderIncoming(cMessage *msg)
{
    //Query handshake reply
    if (msg->getKind() == MK_QUERY_REPLY || strcmp(msg->getName(), "query_reply") == 0) {
        EV << "TIC: Receiver reports W=" << (int)msg->par("W") << "\n";
        if (sendInterval > 0)
            scheduleAt(simTime() + sendInterval, sendEvent);
        delete msg;
        return;
    }

    if (msg->getKind() == MK_RR || strcmp(msg->getName(), "RR") == 0) {
        int ack = (int)msg->par("ack");
        EV << "TIC: Received RR ack=" << ack << "\n";

        while (sendBase != ack) {
            delete outstanding[sendBase];
            outstanding[sendBase] = nullptr;
            sendBase = (sendBase + 1) % MOD;
        }

        if (sendBase == nextSeq) {
            if (timeoutEvent->isScheduled())
                cancelEvent(timeoutEvent);
        } else {
            if (timeoutEvent->isScheduled())
                cancelEvent(timeoutEvent);
            scheduleAt(simTime() + timeout, timeoutEvent);
        }

        delete msg;
        return;
    }

    delete msg;
}

//Receiver logic
void Txc1::handleReceiverIncoming(cMessage *msg)
{
    //Query handshake request
    if (msg->getKind() == MK_QUERY_REQUEST || strcmp(msg->getName(), "query_request") == 0) {
        cMessage *reply = QueryReply(windowSize);
        send(reply, "out");
        delete msg;
        return;
    }

    if (msg->getKind() == MK_DATA || strcmp(msg->getName(), "DATA") == 0) {
        recvBuffer.insert(msg);
        processOneBufferedData();
        return;
    }

    delete msg;
}

void Txc1::processOneBufferedData()
{
    if (recvBuffer.isEmpty())
        return;

    cMessage *msg = check_and_cast<cMessage *>(recvBuffer.pop());
    int seq = (int)msg->par("seq");

    if (shouldDropNow()) {
        EV << "TOC: DATA seq=" << seq << " lost/corrupted\n";
        cMessage *rr = makeRR(expectedSeq);
        send(rr, "out");

        delete msg;
        return;
    }

    if (seq == expectedSeq) {
        EV << "TOC: Accepted DATA seq=" << seq << "\n";
        expectedSeq = (expectedSeq + 1) % MOD;
        recvCount++;
        EV << "TOC: After accept -> expectedSeq=" << expectedSeq << ", recvCount=" << recvCount << "\n";
    } else {
        EV << "TOC: Out-of-order DATA seq=" << seq
           << " expected=" << expectedSeq << " discard\n";

        cMessage *rr = makeRR(expectedSeq);
        send(rr, "out");

        delete msg;
        return;
    }

    delete msg;

    // Send Receive ready after packets received
    if (recvCount >= ackAfterN) {
        cMessage *rr = makeRR(expectedSeq);
        EV << "TOC: Send RR ack=" << expectedSeq
           << " after " << recvCount << " packets\n";
        send(rr, "out");
        recvCount = 0;
    }
}

void Txc1::finish()
{
    if (sendEvent)
        cancelAndDelete(sendEvent);
    sendEvent = nullptr;

    if (timeoutEvent)
        cancelAndDelete(timeoutEvent);
    timeoutEvent = nullptr;

    for (auto &p : outstanding) {
        delete p;
        p = nullptr;
    }

    while (!recvBuffer.isEmpty()) {
        cMessage *m = (cMessage *)recvBuffer.pop();
        delete m;
    }
}
