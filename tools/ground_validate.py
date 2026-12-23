"""Validate diagnostic terrain OBJ structure without changing source geometry."""
def validate(lines):
    block = -1
    vertices = faces = 0
    for line in lines:
        a = line.split()
        if not a:
            continue
        if a[0] == 'o':
            if vertices != (block+1)*289 or faces != (block+1)*512:
                raise ValueError('incomplete terrain block')
            block += 1
            if block >= 36 or a != ['o', f'ground_{block:02d}']:
                raise ValueError('invalid block identifier')
        elif a[0] == 'v':
            if block < 0 or len(a) != 4 or vertices >= (block+1)*289 or faces != block*512:
                raise ValueError('invalid vertex record')
            tuple(map(int,a[1:]))
            vertices += 1
        elif a[0] == 'f':
            if block < 0 or len(a) != 4 or vertices != (block+1)*289 or faces >= (block+1)*512:
                raise ValueError('invalid face record')
            ids = tuple(map(int,a[1:]))
            if len(set(ids)) != 3 or not all(block*289 < i <= vertices for i in ids):
                raise ValueError('invalid face indices')
            faces += 1
        else:
            raise ValueError('unsupported terrain directive')
    if (block,vertices,faces) != (35,10404,18432):
        raise ValueError('incomplete terrain archive')
    return vertices,faces
