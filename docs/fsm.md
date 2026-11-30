# Implemented FSMs

These diagrams describe the final source. BTNn means a consumed debounced press; only BTN2/BTN3 tuning actions accept hold-repeat events. BTN1 takes priority over other actions in the same iteration. Transitions between modes clear all events and suppress held buttons until release.

## Global modes

```mermaid
stateDiagram-v2
    [*] --> Automatic: initialize RED_GREEN
    Automatic --> Manual: BTN1 / inherit current Auto phase
    Manual --> TuneRed: BTN1 / drafts = active
    TuneRed --> TuneAmber: BTN1 / discard unconfirmed edit
    TuneAmber --> TuneGreen: BTN1 / discard unconfirmed edit
    TuneGreen --> NightWarning: BTN1 / stop tuning timers
    NightWarning --> Automatic: BTN1 / stop night timer, restart RED_GREEN
    TuneRed --> TuneRed: BTN4 / confirm Red draft
    TuneAmber --> TuneAmber: BTN4 / confirm Amber or enter Error Wait
    TuneGreen --> TuneGreen: BTN4 / validate or enter Error Wait
```

Error Wait is owned by tuning. BTN1 there returns to Tune Red while retaining confirmed drafts, regardless of the step that raised the error. Timer-based correction stays at the error's original step; rollback returns to Tune Red. No tuning confirmation automatically advances to another global mode.

## Automatic

```mermaid
stateDiagram-v2
    [*] --> RED_GREEN
    RED_GREEN --> RED_AMBER: elapsed G seconds
    RED_AMBER --> GREEN_RED: elapsed A seconds
    GREEN_RED --> AMBER_RED: elapsed G seconds
    AMBER_RED --> RED_GREEN: elapsed A seconds
```

For RED_GREEN the countdowns are remaining green + A / remaining green; for GREEN_RED they are reversed. In amber phases both show remaining amber. Counts round remaining milliseconds upward to seconds. Each invocation changes at most one phase. Lateness below 10 ms is carried; lateness >=10 ms rebases the next phase to the current time. Initializing with a valid phase argument retains that phase; the normal startup and Night exit pass 0 and start RED_GREEN. BTN1 globally enters Manual with the currently displayed phase.

## Manual

```mermaid
stateDiagram-v2
    [*] --> InheritedPhase
    state choose_phase <<choice>>
    InheritedPhase --> choose_phase
    choose_phase --> RED_GREEN: Auto phase 1 or invalid argument
    choose_phase --> RED_AMBER: Auto phase 2
    choose_phase --> GREEN_RED: Auto phase 3
    choose_phase --> AMBER_RED: Auto phase 4
    RED_GREEN --> RED_AMBER: BTN2
    RED_AMBER --> GREEN_RED: BTN2
    GREEN_RED --> AMBER_RED: BTN2
    AMBER_RED --> RED_GREEN: BTN2
```

All phases are held indefinitely until BTN2 or a global mode change. BTN3/BTN4 have no manual action.

## Timing adjustment substate

The same editing substate is used in Red, Amber and Green modes.

```mermaid
stateDiagram-v2
    [*] --> Edit: edit = confirmed draft for selected mode
    Edit --> Edit: BTN2 / increment up to 99
    Edit --> Edit: BTN3 / decrement down to 1
    Edit --> Edit: BTN2 and BTN3 / no change
    Edit --> StepConfirmed: BTN4 in Red / draft Red = edit
    Edit --> StepConfirmed: BTN4 in Amber with R >= A / draft Amber = edit
    Edit --> ErrorWait: BTN4 in Amber with R < A
    Edit --> ValidateFinal: BTN4 in Green / draft Green = edit
    ValidateFinal --> SavedAll: valid / commit all drafts
    ValidateFinal --> ErrorWait: invalid / choose correction or rollback
    StepConfirmed --> Edit: 1 second elapsed
    SavedAll --> Edit: 1 second elapsed
    StepConfirmed --> Edit: BTN2 or BTN3 or BTN4 / process action immediately
    SavedAll --> Edit: BTN2 or BTN3 or BTN4 / process action immediately
    Edit --> NextMode: BTN1 / discard unconfirmed edit
    StepConfirmed --> NextMode: BTN1
    SavedAll --> NextMode: BTN1
    ErrorWait --> EditRed: BTN1 / preserve drafts, show EDIT notice
```

`NextMode` means Red→Amber, Amber→Green, Green→Night (Night starts amber ON). StepConfirmed and SavedAll share the internal SAVED substate. Tuning outputs blink in EDIT and SAVED; Error Wait overrides outputs to all-red. Increase/decrease runs before confirmation when BTN4 accompanies an adjustment; BTN1 wins over both.

## Validation and error recovery

```mermaid
flowchart TD
    Confirm[Green confirmed] --> Valid{All values 1..99 and R = G + A?}
    Valid -->|yes| Commit[Commit active and drafts / SAVED 1 second]
    Valid -->|no| Relation{R less than G + A?}
    Relation -->|yes| Sum{G and A positive, sum at most 99?}
    Sum -->|yes| ProposeR[Pending R = G + A / FIX countdown]
    Sum -->|no| Revert[REV countdown / active unchanged]
    Relation -->|no| Difference{R greater than A and R at most 99?}
    Difference -->|yes| ProposeG[Pending G = R - A / FIX countdown]
    Difference -->|no| Revert
    Early[Amber confirmed with R less than A] --> Revert
    ProposeR --> Wait[Error Wait / both roads RED / 10 seconds]
    ProposeG --> Wait
    Revert --> Wait
    Wait -->|BTN1 first| ManualEdit[Tune Red / keep confirmed drafts / EDIT notice]
    Wait -->|timeout| Recheck{Fix enabled and pending values fully valid?}
    Recheck -->|yes| Fixed[Commit / return original tuning step / SAVED]
    Recheck -->|no| Rollback[Retain active / drafts = active / Tune Red EDIT]
```

Normal UI values are always clamped to 1..99. The full commit guard validates every corrected candidate again. Environment updates are suppressed while Error Wait owns row 2; the one-second manual-edit notice also temporarily replaces that row.

## Night and Warning (mode 6)

```mermaid
stateDiagram-v2
    [*] --> AmberOn
    AmberOn --> AmberOff: 500 ms expired
    AmberOff --> AmberOn: 500 ms expired
    AmberOn --> WarningRed: BTN2 / stop blink timer
    AmberOff --> WarningRed: BTN2 / stop blink timer
    WarningRed --> AmberOn: BTN2 / start new 500 ms timer
    AmberOn --> Automatic: BTN1
    AmberOff --> Automatic: BTN1
    WarningRed --> Automatic: BTN1
    Automatic --> [*]: restart RED_GREEN
```

BTN1 is consumed globally before BTN2 can toggle. Warning maintains all-red. BTN3/BTN4 and hold events have no action. The environment row remains available. Blink expiration toggles once and restarts from the time of handling; cooperative stalls can stretch the blink period.
