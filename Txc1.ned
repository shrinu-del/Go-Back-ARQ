simple Txc1
{
    parameters:
        bool isSenderNode;
        int windowSize;
        int ackAfterN;
        double sendRate;
        double timeout;
        double errorRate;

    gates:
        input in;
        output out;
}