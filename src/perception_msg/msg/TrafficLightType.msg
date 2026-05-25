# ----- Shape (Traffic Light Type) -----
uint8 TYPE_UNKNOWN      = 0
uint8 TYPE_ROUND        = 1
uint8 TYPE_UP           = 2
uint8 TYPE_DOWN         = 3
uint8 TYPE_LEFT         = 4
uint8 TYPE_RIGHT        = 5
uint8 TYPE_TURN_AROUND  = 6
uint8 TYPE_PROHIBIT     = 7
uint8 TYPE_COUNTDOWN    = 8
uint8 TYPE_SCRIPT       = 9

# ----- Status (Traffic Light Status) -----
uint8 STATUS_UNKNOWN = 0
uint8 STATUS_BLACK   = 1
uint8 STATUS_RED     = 2
uint8 STATUS_YELLOW  = 3
uint8 STATUS_GREEN   = 4

# ----- Fields -----
uint8 shape   # use one of TYPE_*
uint8 status  # use one of STATUS_*