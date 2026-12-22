"""Validation helpers for versioned SDK inputs."""


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique(pairs):
    obj = dict(pairs)
    require(len(pairs) == len(obj), 'duplicate object field')
    return obj
