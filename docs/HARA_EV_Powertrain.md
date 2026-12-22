# Hazard Analysis and Risk Assessment — norxs automotive-idps-agent

**Revision:** 2.0.0
**Date:** 2026-12-22
**Method:** ISO 26262-3:2018, hazard analysis and risk assessment
**Related:** [TARA_EV_Powertrain.md](TARA_EV_Powertrain.md)
**(c) 2026 norxs Technology LLC. All rights reserved.**

---

## 1. Scope

The analysis covers the functions behind the example policy: the limit for the charge
current and the torque request in the powertrain zone of an electric vehicle, and the agent
between their sender and their receivers.

ISO 26262 looks at the malfunctioning behaviour of the functions, whatever its cause.
Deliberate manipulation is a cause that the threat analysis covers. It takes the severity
for its impact rating from here.

Vehicle, driving situations and receivers are not known in this repository. The ratings are
qualitative ratings of the authors for a passenger car. A vehicle project repeats the
analysis for its own item.

---

## 2. Hazards

S, E and C are the classes for severity, exposure and controllability. The ASIL follows
from Table 4 of ISO 26262-3:2018.

| ID | Hazardous event | S | E | C | ASIL |
|----|-----------------|---|---|---|------|
| **H1** | The limit for the charge current is above the value that the cells permit. Cells overheat, the vehicle can catch fire | S3 | E4 | C3 | **D** |
| **H2** | The inverter gets no torque requests or outdated ones. The drive torque is lost at high speed | S3 | E4 | C2 | **C** |
| **H3** | Control units of the zone are overloaded by service discovery messages and react late | S2 | E3 | C2 | **A** |
| **H4** | The torque request contains a wrong value. The vehicle accelerates or brakes without a request of the driver | S3 | E4 | C2 | **C** |
| **H5** | The agent itself drops, delays or loses correct messages in in-line mode. The effect is that of H2 | S3 | E4 | C2 | **C** |

Reasons for the classes:

- **Severity.** Fire (H1) and collisions at high speed (H2, H4, H5) can be fatal. H3
  degrades functions but leaves their basic operation.
- **Exposure.** Charging, recuperation and driving at high speed belong to almost every
  trip. H3 needs a situation in which a late reaction matters.
- **Controllability.** The driver does not notice H1 before the damage. In the other cases
  most drivers can steer, brake and stop.

Revision 1 gave ASIL D for H2 and H4 and ASIL C for H3. The table of the standard gives C
and A for the classes above.

---

## 3. Safety Goals

| ID | Goal | Hazard | ASIL |
|----|------|--------|------|
| **SG-1** | The battery management does not adopt a limit for the charge current that the cells do not permit | H1 | D |
| **SG-2** | The inverter detects missing and outdated torque requests and goes into a defined state | H2, H5 | C |
| **SG-3** | Control units of the zone keep their time limits under a high load of service discovery messages | H3 | A |
| **SG-4** | The inverter does not carry out a corrupted torque request | H4 | C |

---

## 4. Contribution of the Agent

| Goal | What the agent does | What remains with others |
|------|---------------------|--------------------------|
| SG-1 | Refuses `SetMaxChargeCurrent` from any other sender than the vehicle control unit | The battery management checks every limit against its own cell data. The agent does not know whether a value from the permitted sender is right |
| SG-2 | Refuses torque requests that are repeated, out of sequence or too frequent | The inverter supervises the arrival of torque requests with its own E2E state machine and timeout |
| SG-3 | Limits service discovery messages to 500 per second | The switch limits the rate per port |
| SG-4 | Refuses torque requests with a wrong length, data ID, counter or CRC | The inverter checks the E2E header itself. Errors can also arise between the agent and the receiver |

The agent is an additional barrier. It does not replace a safety mechanism of a receiver, and
no safety goal may depend on it alone.

---

## 5. Requirements for the Agent

| ID | Requirement | From | Verified by |
|----|-------------|------|-------------|
| **SR-1** | A request of a restricted method is accepted only with the client ID and the IP address of its client, a response only with the address of the server | SG-1 | `RuleEngine.RestrictedMethodNeedsClientIdAndAddress`, `RuleEngine.ResponsesComeFromTheServer` |
| **SR-2** | Torque requests above 1,100 per second are refused; requests of other senders do not count | SG-2 | `RuleEngine.RequestsAboveTheLimitAreViolations`, `RuleEngine.ForeignRequestsDoNotUseUpTheLimit` |
| **SR-3** | Service discovery messages above 500 per second are refused | SG-3 | `RuleEngine.ServiceDiscoveryFlood` |
| **SR-4** | A torque request is accepted only with a valid header of E2E Profile 4 | SG-4 | `RuleEngine.TorqueRequestNeedsAValidE2eHeader`, `E2eProfile4.*` |
| **SR-5** | A sender that has been restarted is accepted again after two seconds at most | SG-2 | `RuleEngine.RestartedSenderIsAcceptedAfterASilentWindow` |
| **SR-6** | Lost frames are reported | SG-2 | code review of `IdpsAgent::tick()` |

The limit of SR-2 lies ten percent above the nominal 1,000 requests per second. A limit of
exactly 1,000 would refuse correct requests at the border of two windows.

---

## 6. Assumptions of Use

| ID | Assumption |
|----|------------|
| **AoU-1** | The receivers check E2E headers, value ranges and timeouts themselves |
| **AoU-2** | In-line mode is used only where the receivers tolerate an interruption of the connection, for example during a restart of the agent |
| **AoU-3** | A service manager starts the agent before the network traffic and restarts it after a fault (`deploy/automotive-idps-agent.service`) |
| **AoU-4** | Delay and jitter of the in-line mode are measured on the target and fit into the time budget of the functions |
| **AoU-5** | The agent runs in a Linux process. If a project assigns an ASIL to it, the project shows freedom from interference and the integrity of the operating system |

---

*(c) 2026 norxs Technology LLC. All rights reserved.*
