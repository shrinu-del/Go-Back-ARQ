# Go-Back-N ARQ simulation in OMNeT++

A C++ simulation of Go-Back-N ARQ: reliable, in-order delivery over a link with long delay and frame loss. Written as coursework for the M.Eng. Information Technology at SRH University Heidelberg.

## How it works

- `tic` is the sender and `toc` is the receiver. The link has a 500 ms delay in each direction.
- The sender asks for the receiver's window size, then starts sending data frames.
- Frames carry 3-bit sequence numbers (0 to 7). The sender keeps a copy of every unacknowledged frame.
- The receiver sends a cumulative acknowledgement (RR) after `ackAfterN` accepted frames, and immediately when a frame is lost or out of order.
- When the timer expires, the sender repeats all unacknowledged frames.

## Parameters (`omnetpp.ini`)

| Parameter | Set on | Meaning | Value |
|---|---|---|---|
| `windowSize` | `tic` | Most unacknowledged frames; must be 7 or less | 6 |
| `sendRate` | `tic` | Frames per second | 5 |
| `timeout` | `tic` | Retransmission timer in seconds | 2.0 |
| `ackAfterN` | `toc` | Accepted frames per acknowledgement | 3 |
| `errorRate` | `toc` | Probability that a data frame is lost | 0.0 |

Set `*.toc.errorRate = 0.2` to see losses and retransmissions.

## Run

1. Create an empty OMNeT++ project and copy the four source files into it.
2. Build the project and run `omnetpp.ini`.
3. Follow the sender (`TIC`) and receiver (`TOC`) messages in the event log.

## Files

| File | Content |
|---|---|
| `txc1.cc` | Sender and receiver logic |
| `Txc1.ned` | Module parameters and gates |
| `TicTocGBN.ned` | Network with two nodes and the link delay |
| `omnetpp.ini` | Simulation settings |

## Limits

- Losses are independent; there is no burst loss.
- Only data frames can be lost, not acknowledgements.
- The sender logs the receiver's window size but does not apply it.
- `windowSize` is not checked against the sequence number range.
