#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <float.h>
#include <math.h>

typedef int Key;
typedef int Value;

static unsigned long long GLOBAL_TIME = 1;

/* ================= NODE ================= */

typedef struct Node {
    Key key;
    Value val;
    struct Node *left, *right, *parent;
    unsigned long long freq;
    unsigned long long last_access;
} Node;

Node* createNode(Key k, Value v) {
    Node* n = (Node*)malloc(sizeof(Node));
    n->key = k;
    n->val = v;
    n->left = n->right = n->parent = NULL;
    n->freq = 0;
    n->last_access = 0;
    return n;
}

/* ================= SPLAY TREE ================= */

typedef struct {
    Node* root;
    unsigned long long FREQ_THRESHOLD;
    unsigned long long rotations;
    unsigned long long hits;
    unsigned long long misses;
    size_t nodeCount;
} AdaptiveSplayTree;

void initTree(AdaptiveSplayTree* t, unsigned long long threshold) {
    t->root = NULL;
    t->FREQ_THRESHOLD = threshold;
    t->rotations = 0;
    t->hits = 0;
    t->misses = 0;
    t->nodeCount = 0;
}

void rotateLeft(AdaptiveSplayTree* t, Node* x) {
    Node* y = x->right;
    if (!y) return;

    x->right = y->left;
    if (y->left) y->left->parent = x;

    y->parent = x->parent;

    if (!x->parent) t->root = y;
    else if (x == x->parent->left) x->parent->left = y;
    else x->parent->right = y;

    y->left = x;
    x->parent = y;

    t->rotations++;
}

void rotateRight(AdaptiveSplayTree* t, Node* x) {
    Node* y = x->left;
    if (!y) return;

    x->left = y->right;
    if (y->right) y->right->parent = x;

    y->parent = x->parent;

    if (!x->parent) t->root = y;
    else if (x == x->parent->left) x->parent->left = y;
    else x->parent->right = y;

    y->right = x;
    x->parent = y;

    t->rotations++;
}

void splay(AdaptiveSplayTree* t, Node* x) {
    while (x->parent) {
        Node* p = x->parent;
        Node* g = p->parent;

        if (!g) {
            if (x == p->left) rotateRight(t, p);
            else rotateLeft(t, p);
        }
        else if (x == p->left && p == g->left) {
            rotateRight(t, g);
            rotateRight(t, p);
        }
        else if (x == p->right && p == g->right) {
            rotateLeft(t, g);
            rotateLeft(t, p);
        }
        else if (x == p->right && p == g->left) {
            rotateLeft(t, p);
            rotateRight(t, g);
        }
        else {
            rotateRight(t, p);
            rotateLeft(t, g);
        }
    }
    t->root = x;
}

Node* findNode(AdaptiveSplayTree* t, Key k) {
    Node* cur = t->root;
    while (cur) {
        if (k == cur->key) return cur;
        if (k < cur->key) cur = cur->left;
        else cur = cur->right;
    }
    return NULL;
}

void insertNode(AdaptiveSplayTree* t, Key k, Value v) {

    if (!t->root) {
        t->root = createNode(k, v);
        t->root->last_access = ++GLOBAL_TIME;
        t->nodeCount = 1;
        return;
    }

    Node* cur = t->root;
    Node* parent = NULL;

    while (cur) {
        parent = cur;
        if (k < cur->key) cur = cur->left;
        else if (k > cur->key) cur = cur->right;
        else {
            cur->val = v;
            return;
        }
    }

    Node* node = createNode(k, v);
    node->parent = parent;
    node->last_access = ++GLOBAL_TIME;

    if (k < parent->key) parent->left = node;
    else parent->right = node;

    t->nodeCount++;
    splay(t, node);
}

Value* accessNode(AdaptiveSplayTree* t, Key k) {

    Node* n = findNode(t, k);
    if (!n) {
        t->misses++;
        return NULL;
    }

    t->hits++;
    n->freq++;
    n->last_access = ++GLOBAL_TIME;

    if (n->freq >= t->FREQ_THRESHOLD)
        splay(t, n);
    else if (n->parent) {
        if (n == n->parent->left) rotateRight(t, n->parent);
        else rotateLeft(t, n->parent);
    }

    return &n->val;
}

/* ================= ERASE ================= */

void eraseRoot(AdaptiveSplayTree* t) {

    if (!t->root) return;

    Node* oldRoot = t->root;

    if (!t->root->left && !t->root->right) {
        t->root = NULL;
    }
    else if (!t->root->left) {
        t->root = t->root->right;
        t->root->parent = NULL;
    }
    else if (!t->root->right) {
        t->root = t->root->left;
        t->root->parent = NULL;
    }
    else {
        Node* leftSub = t->root->left;
        Node* rightSub = t->root->right;

        leftSub->parent = NULL;
        rightSub->parent = NULL;

        Node* maxLeft = leftSub;
        while (maxLeft->right)
            maxLeft = maxLeft->right;

        t->root = leftSub;
        splay(t, maxLeft);

        t->root->right = rightSub;
        rightSub->parent = t->root;
    }

    free(oldRoot);
    t->nodeCount--;
}

void eraseKey(AdaptiveSplayTree* t, Key k) {
    Node* n = findNode(t, k);
    if (!n) return;
    splay(t, n);
    eraseRoot(t);
}

/* ================= EVICTION ================= */

void collectNodes(Node* n, Node** arr, int* idx) {
    if (!n) return;
    arr[(*idx)++] = n;
    collectNodes(n->left, arr, idx);
    collectNodes(n->right, arr, idx);
}

Key chooseEviction(AdaptiveSplayTree* t, double alpha) {

    if (!t->root) return 0;

    Node** arr = malloc(sizeof(Node*) * t->nodeCount);
    int idx = 0;
    collectNodes(t->root, arr, &idx);

    unsigned long long maxFreq = 1, maxTime = 1;

    for (int i = 0; i < idx; i++) {
        if (arr[i]->freq > maxFreq) maxFreq = arr[i]->freq;
        if (arr[i]->last_access > maxTime) maxTime = arr[i]->last_access;
    }

    double bestScore = DBL_MAX;
    Node* bestNode = arr[0];

    for (int i = 0; i < idx; i++) {
        double nf = (double)arr[i]->freq / maxFreq;
        double nr = (double)arr[i]->last_access / maxTime;
        double score = alpha * nf + (1.0 - alpha) * nr;

        if (score < bestScore) {
            bestScore = score;
            bestNode = arr[i];
        }
    }

    Key victim = bestNode->key;
    free(arr);
    return victim;
}

/* ================= CACHE ================= */

typedef struct {
    AdaptiveSplayTree tree;
    size_t capacity;
    double alpha;
    size_t evictions;
} Cache;

void initCache(Cache* c, size_t cap,
               unsigned long long threshold,
               double alpha) {

    initTree(&c->tree, threshold);
    c->capacity = cap;
    c->alpha = alpha;
    c->evictions = 0;
}

void put(Cache* c, Key k, Value v) {
    insertNode(&c->tree, k, v);

    while (c->tree.nodeCount > c->capacity) {
        Key victim = chooseEviction(&c->tree, c->alpha);
        eraseKey(&c->tree, victim);
        c->evictions++;
    }
}

Value* get(Cache* c, Key k) {
    return accessNode(&c->tree, k);
}

/* ================= WORKLOAD GENERATION ================= */

void generateSequential(int* trace, unsigned long long n, int keySpace) {
    for (unsigned long long i = 0; i < n; i++)
        trace[i] = (i % keySpace) + 1;
}

void generateRandom(int* trace, unsigned long long n, int keySpace) {
    for (unsigned long long i = 0; i < n; i++)
        trace[i] = rand() % keySpace + 1;
}

void generateSkewed(int* trace, unsigned long long n,
                    int keySpace, int hotKeys, double hotProb) {

    for (unsigned long long i = 0; i < n; i++) {
        double p = (double)rand() / RAND_MAX;
        if (p < hotProb)
            trace[i] = (rand() % hotKeys) + 1;
        else
            trace[i] = (rand() % (keySpace - hotKeys)) + hotKeys + 1;
    }
}

/* ================= MAIN BENCHMARK ================= */

int main() {

    const unsigned long long NUM_OPS = 100000;
    const int KEY_SPACE = 1000;
    const size_t CAPACITY = 100;
    const unsigned long long FREQ_THRESHOLD = 3;

    double alphas[] = {0.2, 0.5, 0.8};

    srand(42);

    int* trace = malloc(sizeof(int) * NUM_OPS);

    printf("workload,alpha,hits,misses,rotations,evictions,time_sec\n");

    for (int w = 0; w < 3; w++) {

        if (w == 0) generateSequential(trace, NUM_OPS, KEY_SPACE);
        else if (w == 1) generateRandom(trace, NUM_OPS, KEY_SPACE);
        else generateSkewed(trace, NUM_OPS, KEY_SPACE, 50, 0.8);

        const char* workload =
            (w == 0) ? "sequential" :
            (w == 1) ? "random" : "skewed";

        for (int a = 0; a < 3; a++) {

            Cache cache;
            initCache(&cache, CAPACITY, FREQ_THRESHOLD, alphas[a]);

            clock_t start = clock();

            for (unsigned long long i = 0; i < NUM_OPS; i++) {
                if (!get(&cache, trace[i]))
                    put(&cache, trace[i], trace[i] * 10);
            }

            clock_t end = clock();
            double elapsed =
                (double)(end - start) / CLOCKS_PER_SEC;

            printf("%s,%.2f,%llu,%llu,%llu,%zu,%.6f\n",
                   workload,
                   alphas[a],
                   cache.tree.hits,
                   cache.tree.misses,
                   cache.tree.rotations,
                   cache.evictions,
                   elapsed);
        }
    }

    free(trace);
    return 0;
}