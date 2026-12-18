enum bones : int
{
    // Columna
    head = 7,
    neck = 6,
    chest = 5,
    spine_mid = 4,
    lower_spine = 3,
    pelvis = 2,

    // Brazo izquierdo
    left_shoulder = 9,
    left_arm = 10,
    left_hand = 11,

    // Brazo derecho
    right_shoulder = 13,
    right_arm = 14,
    right_hand = 15,

    // Pierna derecha
    right_hip = 17,
    right_knee = 18,
    right_feet = 19,

    // Pierna izquierda
    left_hip = 20,
    left_knee = 21,
    left_feet = 22
};

struct BoneConnection
{
    int bone1;
    int bone2;

    BoneConnection(int b1, int b2) : bone1(b1), bone2(b2) {}
};

extern BoneConnection boneConnections[];
