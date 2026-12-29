"""The live review set. These are the named game slots, not a dense renumbering."""
DIRECTIONS=('Ahead','Front right','Right','Back right','Behind','Back left','Left','Front left')
FINISHES=('Ground gather','Ground moving','Jumping')
CATCHES=tuple(f'WR{i+1:03}' for i in range(len(DIRECTIONS)*len(FINISHES)))
TOUCHDOWNS=tuple(range(92,102))
EXPRESSIONS=(*range(12,21),*range(42,53),*range(67,78),*TOUCHDOWNS)
GESTURES=(*EXPRESSIONS,*range(142,148))
CONTROLLED=(148,*range(1,12),*GESTURES)
BOOK=(*range(910,922),930,931)
CURRENT={*(f'RY{i:03}' for i in CONTROLLED),*(f'PB{i}' for i in BOOK),
         *(f'GM{n}{i}' for n in (7,8) for i in (1,2,3)),*CATCHES}


def catch_name(i):
    direction,variant=divmod(i,len(FINISHES))
    return f'{DIRECTIONS[direction]} · {FINISHES[variant]}'


def comparable(c, old):
    # The WR and expression slots were reassigned. An equal row number no
    # longer establishes any correspondence with the old animation.
    key=c['id']
    return bool(old and key in CURRENT and key not in CATCHES and
                not (key.startswith('RY') and int(key[2:]) in EXPRESSIONS) and
                old['fmt'] in ('ue','old') and c['fmt']=='ue' and
                all(c[k]==old[k] for k in ['id','name','group','cast']))
