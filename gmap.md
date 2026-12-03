All values little-endian.

format version                  uint32

map name                        uint32 length + UTF-8 bytes

player start                    float x, y, rotation
player end                      int32 x, y (tile)

grid dimensions                 uint32 w, h
grid data                       w*h bytes, row by row (bit 7 = wall, bits 0-6 = texture index)

tile texture count              uint32
per tile texture                uint32 byte size + png data (power-of-two width and height)

enemy count                     uint32
per enemy                       float x, y

fog density                     float
fog color                       3 uint8 (r, g, b)
camera horizontal fov           float (degrees)
