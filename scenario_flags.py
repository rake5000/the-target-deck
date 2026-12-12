# Scenario token order in the exact Windows 114-B game's campaign parser.
SCENARIO_FLAGS = {
    'ANY': 1,
    'CLEAR_MAP': 2,
    'HOSTAGE': 4,
    'ABDUCTION': 8,
    'BOMB': 16,
    'RAID': 32,
    'RESCUE': 64,
}


def scenario_flags(tokens):
    return sum(SCENARIO_FLAGS[token] for token in set(tokens))
