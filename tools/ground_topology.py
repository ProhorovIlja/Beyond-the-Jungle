"""Candidate terrain topology from the Level 01 spatial query, not renderer."""
def triangles(attributes):
    if len(attributes) != 256:
        raise ValueError('expected 256 cell attributes')
    for row in range(16):
        for col in range(16):
            i = row*17+col
            # Stage 075 query indexes attributes in transposed order.
            a = attributes[col*16+row]
            pairs = ((0,17,1),(1,17,18)) if a & 128 else ((1,0,18),(18,0,17))
            for t in pairs:
                yield tuple(i+j for j in t)
