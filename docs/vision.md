# The ViewFerry vision

**English** · [简体中文](zh/vision.md)

**Write a window once in C++. Use it locally, continue on another machine, or let an agent inspect it and perform the actions you authorize.**

This document describes the experience we want to build. See the [roadmap](plan.md) for progress and the [design notes](design.md) for engineering decisions.

## A window that follows a running task

A workstation is running a computation that takes hours. The program already has a thread pool, a task queue, and a shutdown procedure. A developer adds a window with a progress bar, a list of results, a pause button, and a custom waveform display.

**At the workstation.** A worker thread opens the window. The task keeps running, and several threads update controls directly. The user drags the waveform and selects a result. Ordinary C++ callbacks handle these events. The user can open a second window at any time.

**Away from the workstation.** The user connects to that window from a laptop. The laptop receives the current state, then only changes. When progress moves from 51% to 52%, the host only needs to identify the changed value and send the update. The laptop can reuse icons it already has and render for its own display. A static window needs no repeated frames.

**A colleague joins.** The colleague has viewing permission. When the user presses Pause on the laptop, the host checks authorization and task state, then calls the same pause handler used locally. Both people see the confirmed result. If the task has already finished, the requester learns why the action did not run.

**An agent connects.** The user asks, “Read the current progress and tell me the last result when the task pauses.” The agent can query progress, subscribe to changes, and read authorized results. It cannot resume the task without permission. The interaction works at any screen resolution and leaves the user's mouse free.

**The last viewer leaves.** Disconnecting ends that viewing session. The application decides whether to keep computing, when to destroy the window, and when to exit. A client that reconnects to a window that still exists gets the latest state from the host.

## What developers can build

### Add a window to an existing program

Keep your entry point, scheduler, and application objects. Store windows as ordinary C++ members and customize controls through inheritance. On Windows, each top-level window handles messages independently. Callers can submit updates and choose when to wait for a window to close.

Handwritten C++ is a complete development path. Future optional UI descriptions and visual editors should generate or drive the same controls, preserving custom subclasses and application logic.

### Expose the same action in several places

Consider Pause. The developer maintains one application handler. The control describes the action, when it is available, and how to display the outcome. The application chooses what state to share and who may request each action. A local window can opt into remote access and agent support independently.

| Participant | Request | Who determines the outcome |
|---|---|---|
| Local user | Mouse, keyboard, or other input | The window and application on the host |
| Remote viewer | Subscribe to shared state | The host limits what the viewer can see |
| Remote operator | Request an action on a control | The host validates the request, executes it, and publishes changes |
| Agent | Query, subscribe, or invoke an authorized action | The host checks permissions and returns a readable outcome |

Local clicks and remote requests can trigger the same handler under different permissions. The requester should learn whether an action succeeded even when the UI looks unchanged.

### Share custom controls

Standard controls can share text, selection, and enabled state. The author of a waveform control should also be able to describe its remote representation. For example, send new samples and let the client reuse the existing curve. An agent might only need the time range and peak value.

A class name alone cannot reproduce arbitrary C++ drawing logic on another machine. Controls should declare which capabilities they support. When a client lacks a remote representation, it should explain the limitation and keep the other controls usable.

## Three design decisions

1. **One host has final authority.** One machine runs the application logic for a window. Remote clients never replay application callbacks or take over on disconnect. Automatic failover is outside the current scope.
2. **Traffic should scale with changes.** Measure the initial connection, idle time, and sustained updates separately. Measure progress bars, images, and high-frequency waveforms individually. Their bandwidth costs will differ.
3. **Keep local use lightweight.** A local application needs no extra process, listening port or agent. Start with Win32, then reuse application logic and control behavior on other platforms while preserving layout and visual consistency.

## How to demonstrate success

Show a running program on the host, its window on a second device, and an agent at the same time. Change one value and display what crossed the network. Have a local user and a remote user each trigger an action. Show the two callbacks on the host. Revoke control, disconnect the client, and show the application still working.

Report resource use with the application running locally, along with bandwidth and latency before and after a viewer joins. Developers should be able to judge both the experience and the cost of integration.

[Back to the project](../README.md)
