---- MODULE ValiantPipeline ----
EXTENDS Naturals

Stages == {
    "Init",
    "Phase1Parsing",
    "Phase2Modelling",
    "Phase3Generating",
    "Succeeded",
    "Failed"
}

VARIABLES
    stage,
    ast_valid,
    model_valid,
    makefile_valid,
    failed_seen

vars == <<stage, ast_valid, model_valid, makefile_valid, failed_seen>>

Init ==
    /\ stage = "Init"
    /\ ast_valid = FALSE
    /\ model_valid = FALSE
    /\ makefile_valid = FALSE
    /\ failed_seen = FALSE

Start ==
    /\ stage = "Init"
    /\ stage' = "Phase1Parsing"
    /\ UNCHANGED <<ast_valid, model_valid, makefile_valid, failed_seen>>

FailNow ==
    /\ stage' = "Failed"
    /\ failed_seen' = TRUE
    /\ UNCHANGED <<ast_valid, model_valid, makefile_valid>>

StepPhase1 ==
    /\ stage = "Phase1Parsing"
    /\ \/ /\ stage' = "Phase2Modelling"
          /\ ast_valid' = TRUE
          /\ UNCHANGED <<model_valid, makefile_valid, failed_seen>>
       \/ /\ FailNow
          /\ UNCHANGED ast_valid

StepPhase2 ==
    /\ stage = "Phase2Modelling"
    /\ \/ /\ stage' = "Phase3Generating"
          /\ model_valid' = TRUE
          /\ UNCHANGED <<ast_valid, makefile_valid, failed_seen>>
       \/ /\ FailNow
          /\ UNCHANGED model_valid

StepPhase3 ==
    /\ stage = "Phase3Generating"
    /\ \/ /\ stage' = "Succeeded"
          /\ makefile_valid' = TRUE
          /\ UNCHANGED <<ast_valid, model_valid, failed_seen>>
       \/ /\ FailNow
          /\ UNCHANGED makefile_valid

Done ==
    /\ stage \in {"Succeeded", "Failed"}
    /\ UNCHANGED vars

Next ==
    \/ Start
    \/ StepPhase1
    \/ StepPhase2
    \/ StepPhase3
    \/ Done

Spec == Init /\ [][Next]_vars /\ WF_vars(Next)

TypeOK ==
    /\ stage \in Stages
    /\ ast_valid \in BOOLEAN
    /\ model_valid \in BOOLEAN
    /\ makefile_valid \in BOOLEAN
    /\ failed_seen \in BOOLEAN

SoundSuccessInvariant ==
    (stage = "Succeeded") => (ast_valid /\ model_valid /\ makefile_valid /\ ~failed_seen)

FailClosedInvariant ==
    failed_seen => (stage = "Failed")

Termination == <>(stage \in {"Succeeded", "Failed"})

====
