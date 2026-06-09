/*
 * ============================================================
 *  Mata Kuliah : COSC6070060 - Data Structure
 *  Semester    : Genap 2025-2026
 *  Topik       : Manajemen Kasir Restoran
 *  kelompok    : 1
 *  Anggota     : 1. 2902655653 - Timothy Febyant Sinulingga
 *                2. 2902634655 - ZIVEN WANG
 *                3. 2902643003 - REINO BRILLIAN TOKA
 *                4. 2902691015 - MARK CHRIST
 * ============================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <windows.h>
#define MAX_NAME      100
#define HASH_SIZE     101
#define ALPHA_SIZE    27   
#define MAX_ITEMS     20   
#define RESET   "\033[0m"
#define RED     "\033[1;31m"
#define GREEN   "\033[1;32m"
#define YELLOW  "\033[1;33m"
#define BLUE    "\033[1;34m"
#define PURPLE  "\033[1;35m"
#define CYAN    "\033[1;36m"
#define WHITE   "\033[1;37m"

// STRUKTUR DATA 1: LINKED LIST - Daftar Menu
typedef struct MenuItem {
    int    id;
    char   name[MAX_NAME];
    double price;
    int    category;   /* 1=Makanan 2=Minuman 3=Dessert */
    int    available;  /* 1=tersedia 0=habis */
    struct MenuItem *next;
} MenuItem;

// STRUKTUR DATA 2: TRIE - Pencarian Nama Menu
typedef struct TrieNode {
    struct TrieNode *children[ALPHA_SIZE];
    int    is_end;
    int    menu_id;    /* ID menu jika is_end=1 */
} TrieNode;

// STRUKTUR DATA 3: BST - Pencarian Menu by Harga
typedef struct BSTNode {
    double price;
    int    menu_id;
    char   name[MAX_NAME];
    struct BSTNode *left;
    struct BSTNode *right;
} BSTNode;

// STRUKTUR DATA 4: HASH TABLE - Lookup Menu by ID
typedef struct HashEntry {
    int        menu_id;
    MenuItem  *item;
    struct HashEntry *next;   /* chaining */
} HashEntry;

typedef struct {
    HashEntry *buckets[HASH_SIZE];
    int        count;
} HashTable;

// STRUKTUR DATA 5: QUEUE - Antrian Pesanan
typedef struct OrderItem {
    int    menu_id;
    char   menu_name[MAX_NAME];
    int    qty;
    double subtotal;
} OrderItem;

typedef struct Order {
    int        order_id;
    char       customer[MAX_NAME];
    OrderItem  items[MAX_ITEMS];
    int        item_count;
    double     total;
    struct Order *next;
} Order;

typedef struct {
    Order *front;
    Order *rear;
    int    size;
} Queue;

// STRUKTUR DATA 6: STACK - Riwayat Transaksi (Undo)
typedef struct StackNode {
    Order             data;
    struct StackNode *next;
} StackNode;

typedef struct {
    StackNode *top;
    int        size;
} Stack;

// VARIABEL GLOBAL
MenuItem  *menuList   = NULL;   /* Linked list kepala */
TrieNode  *trieRoot   = NULL;
BSTNode   *bstRoot    = NULL;
HashTable  hashTable;
Queue      orderQueue;
Stack      historyStack;

int nextMenuId  = 1;
int nextOrderId = 1;

// HELPER: Bersihkan layar & tampilan
void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void printHeader(const char *title) {
    printf(CYAN);
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════╗\n");
    printf("║ %-56s ║\n", title);
    printf("╚══════════════════════════════════════════════════════════╝\n");
    printf(RESET);
}

const char *categoryName(int cat) {
    if (cat == 1) return "Makanan";
    if (cat == 2) return "Minuman";
    if (cat == 3) return "Dessert";
    return "Lainnya";
}

// TRIE: fungsi-fungsi
TrieNode *newTrieNode() {
    TrieNode *n = (TrieNode *)calloc(1, sizeof(TrieNode));
    return n;
}

int charIndex(char c) {
    c = tolower(c);
    if (c >= 'a' && c <= 'z') return c - 'a';
    if (c == ' ' || c == '-') return 26;
    return -1;
}

void trieInsert(const char *word, int menu_id) {
    if (!trieRoot) trieRoot = newTrieNode();
    TrieNode *cur = trieRoot;
    for (int i = 0; word[i]; i++) {
        int idx = charIndex(word[i]);
        if (idx < 0) continue;
        if (!cur->children[idx]) cur->children[idx] = newTrieNode();
        cur = cur->children[idx];
    }
    cur->is_end  = 1;
    cur->menu_id = menu_id;
}

/* Cari prefix, kembalikan semua menu_id yang cocok (simpan di hasil[]) */
int trieSearchPrefix(const char *prefix, int *hasil, int maxHasil) {
    if (!trieRoot) return 0;
    TrieNode *cur = trieRoot;
    for (int i = 0; prefix[i]; i++) {
        int idx = charIndex(prefix[i]);
        if (idx < 0 || !cur->children[idx]) return 0;
        cur = cur->children[idx];
    }
    /* DFS dari node saat ini */
    int count = 0;
    /* Gunakan stack sederhana berbasis array untuk DFS */
    TrieNode *stack[500];
    int top = 0;
    stack[top++] = cur;
    while (top > 0 && count < maxHasil) {
        TrieNode *node = stack[--top];
        if (node->is_end) hasil[count++] = node->menu_id;
        for (int i = 0; i < ALPHA_SIZE; i++)
            if (node->children[i]) stack[top++] = node->children[i];
    }
    return count;
}

/* Hapus kata dari trie (tandai is_end=0) */
void trieDelete(const char *word) {
    if (!trieRoot) return;
    TrieNode *cur = trieRoot;
    for (int i = 0; word[i]; i++) {
        int idx = charIndex(word[i]);
        if (idx < 0 || !cur->children[idx]) return;
        cur = cur->children[idx];
    }
    cur->is_end = 0;
}

// BST: fungsi-fungsi
BSTNode *newBSTNode(double price, int id, const char *name) {
    BSTNode *n    = (BSTNode *)malloc(sizeof(BSTNode));
    n->price      = price;
    n->menu_id    = id;
    strcpy(n->name, name);
    n->left = n->right = NULL;
    return n;
}

BSTNode *bstInsert(BSTNode *root, double price, int id, const char *name) {
    if (!root) return newBSTNode(price, id, name);
    if (price < root->price)      root->left  = bstInsert(root->left,  price, id, name);
    else if (price > root->price) root->right = bstInsert(root->right, price, id, name);
    else /* harga sama → pakai kanan */ root->right = bstInsert(root->right, price, id, name);
    return root;
}

/* In-order traversal: tampilkan menu urut harga */
void bstInOrder(BSTNode *root) {
    if (!root) return;
    bstInOrder(root->left);
    printf("  [ID:%2d] %-30s  Rp %8.0f\n", root->menu_id, root->name, root->price);
    bstInOrder(root->right);
}

/* Cari range harga */
void bstRangeSearch(BSTNode *root, double lo, double hi) {
    if (!root) return;
    if (root->price > lo) bstRangeSearch(root->left, lo, hi);
    if (root->price >= lo && root->price <= hi)
        printf("  [ID:%2d] %-30s  Rp %8.0f\n", root->menu_id, root->name, root->price);
    if (root->price < hi) bstRangeSearch(root->right, lo, hi);
}

BSTNode *bstDeleteMin(BSTNode *root, BSTNode **minNode) {
    if (!root->left) { *minNode = root; return root->right; }
    root->left = bstDeleteMin(root->left, minNode);
    return root;
}

BSTNode *bstDelete(BSTNode *root, double price, int id) {
    if (!root) return NULL;
    if (price < root->price)       root->left  = bstDelete(root->left,  price, id);
    else if (price > root->price)  root->right = bstDelete(root->right, price, id);
    else {
        if (root->menu_id == id) {
            if (!root->right) { BSTNode *tmp = root->left; free(root); return tmp; }
            if (!root->left)  { BSTNode *tmp = root->right; free(root); return tmp; }
            BSTNode *succ;
            root->right = bstDeleteMin(root->right, &succ);
            root->price   = succ->price;
            root->menu_id = succ->menu_id;
            strcpy(root->name, succ->name);
            free(succ);
        } else root->right = bstDelete(root->right, price, id);
    }
    return root;
}

// HASH TABLE: fungsi-fungsi
int hashFunc(int id) { return id % HASH_SIZE; }

void hashInit() {
    memset(&hashTable, 0, sizeof(hashTable));
}

void hashInsert(MenuItem *item) {
    int        key  = hashFunc(item->id);
    HashEntry *e    = (HashEntry *)malloc(sizeof(HashEntry));
    e->menu_id      = item->id;
    e->item         = item;
    e->next         = hashTable.buckets[key];
    hashTable.buckets[key] = e;
    hashTable.count++;
}

MenuItem *hashLookup(int id) {
    int        key = hashFunc(id);
    HashEntry *e   = hashTable.buckets[key];
    while (e) {
        if (e->menu_id == id) return e->item;
        e = e->next;
    }
    return NULL;
}

void hashDelete(int id) {
    int        key  = hashFunc(id);
    HashEntry **ep  = &hashTable.buckets[key];
    while (*ep) {
        if ((*ep)->menu_id == id) {
            HashEntry *tmp = *ep;
            *ep = tmp->next;
            free(tmp);
            hashTable.count--;
            return;
        }
        ep = &(*ep)->next;
    }
}

// LINKED LIST: fungsi-fungsi
MenuItem *createMenuItem(const char *name, double price, int category) {
    MenuItem *m = (MenuItem *)malloc(sizeof(MenuItem));
    m->id        = nextMenuId++;
    strncpy(m->name, name, MAX_NAME - 1);
    m->price     = price;
    m->category  = category;
    m->available = 1;
    m->next      = NULL;
    return m;
}

void menuAddItem(const char *name, double price, int category) {
    MenuItem *m = createMenuItem(name, price, category);
    /* Tambah ke linked list */
    m->next  = menuList;
    menuList = m;
    /* Tambah ke trie */
    trieInsert(name, m->id);
    /* Tambah ke BST */
    bstRoot = bstInsert(bstRoot, price, m->id, name);
    /* Tambah ke hash table */
    hashInsert(m);
    printf("  ✅  Menu '%s' (ID:%d) ditambahkan, Rp %.0f\n", name, m->id, price);
}

void menuPrintAll() {
    if (!menuList) { printf("  (Daftar menu kosong)\n"); return; }
    printf("\n");

    printf("┌────┬──────────────────────────────┬──────────┬──────────┬─────────────┐\n");
    printf("│ ID │ Nama Menu                    │ Harga    │ Kategori │ Status      │\n");
    printf("├────┼──────────────────────────────┼──────────┼──────────┼─────────────┤\n");

    for(MenuItem *cur=menuList; cur; cur=cur->next){
        printf("│ %-2d │ %-28s │ Rp%-6.0f │ %-8s │ %-10s │\n",
                cur->id, cur->name, cur->price,
                categoryName(cur->category),
                cur->available ? "🟢 Tersedia" : "🔴 Habis");
    }

    printf("└────┴──────────────────────────────┴──────────┴──────────┴─────────────┘\n");
}

MenuItem *menuFindById(int id) {
    return hashLookup(id);   /* O(1) via hash */
}

int menuUpdate(int id, const char *newName, double newPrice, int newCat) {
    MenuItem *m = hashLookup(id);
    if (!m) return 0;
    /* Hapus dari trie & BST lama */
    trieDelete(m->name);
    bstRoot = bstDelete(bstRoot, m->price, m->id);
    /* Update data */
    strncpy(m->name, newName, MAX_NAME - 1);
    m->price    = newPrice;
    m->category = newCat;
    /* Masukkan kembali */
    trieInsert(m->name, m->id);
    bstRoot = bstInsert(bstRoot, m->price, m->id, m->name);
    return 1;
}

int menuDelete(int id) {
    MenuItem **pp = &menuList;
    while (*pp) {
        if ((*pp)->id == id) {
            MenuItem *del = *pp;
            *pp = del->next;
            trieDelete(del->name);
            bstRoot = bstDelete(bstRoot, del->price, del->id);
            hashDelete(del->id);
            free(del);
            return 1;
        }
        pp = &(*pp)->next;
    }
    return 0;
}

void queueInit() { orderQueue.front = orderQueue.rear = NULL; orderQueue.size = 0; }

Order *newOrder(const char *customer) {
    Order *o      = (Order *)calloc(1, sizeof(Order));
    o->order_id   = nextOrderId++;
    strncpy(o->customer, customer, MAX_NAME - 1);
    o->item_count = 0;
    o->total      = 0;
    o->next       = NULL;
    return o;
}

void enqueue(Order *o) {
    if (!orderQueue.rear) orderQueue.front = orderQueue.rear = o;
    else { orderQueue.rear->next = o; orderQueue.rear = o; }
    orderQueue.size++;
}

Order *dequeue() {
    if (!orderQueue.front) return NULL;
    Order *o = orderQueue.front;
    orderQueue.front = o->next;
    if (!orderQueue.front) orderQueue.rear = NULL;
    orderQueue.size--;
    o->next = NULL;
    return o;
}

void queuePrint() {
    if (!orderQueue.front) { printf("⚠ Tidak ada antrian pesanan.\n"); return; }
    printf("\n");
    printf("┌────┬──────────┬────────────────────┬────────┬────────────┐\n");
    printf("│ No │ Order ID │ Customer           │ Item   │ Total      │\n");
    printf("├────┼──────────┼────────────────────┼────────┼────────────┤\n");
    int pos = 1;
    for (Order *o = orderQueue.front; o; o = o->next){
        printf("│ %-2d │ %-8d │ %-18s │ %-6d │ %-10.0f │\n",
               pos++, o->order_id, o->customer, o->item_count, o->total);
    }
    printf("└────┴──────────┴────────────────────┴────────┴────────────┘\n");
}

// STACK: fungsi-fungsi riwayat
void stackInit() { historyStack.top = NULL; historyStack.size = 0; }

void stackPush(Order *o) {
    StackNode *n = (StackNode *)malloc(sizeof(StackNode));
    n->data      = *o;
    n->next      = historyStack.top;
    historyStack.top  = n;
    historyStack.size++;
}

Order *stackPop() {
    if (!historyStack.top) return NULL;
    StackNode *n  = historyStack.top;
    historyStack.top  = n->next;
    historyStack.size--;
    Order *o = (Order *)malloc(sizeof(Order));
    *o = n->data;
    free(n);
    return o;
}

void stackPrint() {
    if (!historyStack.top) { printf("  (Riwayat kosong)\n"); return; }
    // int pos = 1;
    for (StackNode *n = historyStack.top; n; n = n->next) {
        // printf("  [%d] Order ID:%d - %s | Rp %.0f (SELESAI)\n",
        //        pos++, n->data.order_id, n->data.customer, n->data.total);
        printf("✅ Order #%d | %-20s | Rp %.0f\n",
                n->data.order_id, n->data.customer, n->data.total);
    }
}

// inisialisasi menu 
void initSampleMenu() {
    /* Makanan */
    menuAddItem("Cheescake",            200000, 1);
    menuAddItem("Sate Padang",          25000, 1);
    menuAddItem("Ayam Geprek",          22000, 1);
    menuAddItem("Sate Kacang",          35000, 1);
    menuAddItem("Soto Ayam",            18000, 1);
    menuAddItem("Gado-Gado",            20000, 1);
    menuAddItem("Rendang Daging",       40000, 1);
    menuAddItem("Nasi Uduk",            15000, 1);
    /* Minuman */
    menuAddItem("Es Teh Manis",          8000, 2);
    menuAddItem("Jus Alpukat",          15000, 2);
    menuAddItem("Es Jeruk",             10000, 2);
    menuAddItem("Kopi Hitam",           12000, 2);
    menuAddItem("Teh Tarik",            13000, 2);
    /* Dessert */
    menuAddItem("Es Krim Cokelat",      20000, 3);
    menuAddItem("Pudding Susu",         12000, 3);
    menuAddItem("Pisang Goreng Keju",   15000, 3);
}

int countMenu()
{
    int total=0;

    for(MenuItem *m=menuList;m;m=m->next)
        total++;

    return total;
}

/* --- MENU MANAGEMENT --- */
void menuManagement() {
    int pilih;
    do {
        clearScreen();
        printHeader(" MANAJEMEN MENU");
        printf(YELLOW);
        printf("┌──────────────────────────────────────────────────────┐\n");
        printf("│ 1. Lihat Semua Menu                                  │\n");
        printf("│ 2. Tambah Menu Baru                                  │\n");
        printf("│ 3. Update Menu                                       │\n");
        printf("│ 4. Hapus Menu                                        │\n");
        printf("│ 5. Cari Menu                                         │\n");
        printf("│ 6. Urut Berdasarkan Harga                            │\n");
        printf("│ 7. Cari Rentang Harga                                │\n");
        printf("│ 0. Kembali                                           │\n");
        printf("└──────────────────────────────────────────────────────┘\n");
        printf(RESET);
        printf("  Pilihan: ");
        scanf("%d", &pilih); getchar();

        if (pilih == 1) {
            printHeader(" DAFTAR MENU RESTORAN");
            menuPrintAll();
        }
        else if (pilih == 2) {
            printHeader(" TAMBAH MENU BARU");
            char name[MAX_NAME]; double price; int cat;
            printf("  Nama menu  : "); fgets(name, MAX_NAME, stdin);
            name[strcspn(name, "\n")] = 0;
            printf("  Harga (Rp) : "); scanf("%lf", &price); getchar();
            printf("  Kategori (1=Makanan 2=Minuman 3=Dessert): "); scanf("%d", &cat); getchar();
            menuAddItem(name, price, cat);
        }
        else if (pilih == 3) {
            printHeader(" UPDATE MENU");
            int id; char name[MAX_NAME]; double price; int cat;
            printf("  ID menu yang diupdate: "); scanf("%d", &id); getchar();
            MenuItem *m = menuFindById(id);
            if (!m) { printf("  ⚠ ID tidak ditemukan.\n"); }
            else {
                printf("  Nama baru  (sekarang: %s): ", m->name); fgets(name, MAX_NAME, stdin);
                name[strcspn(name, "\n")] = 0;
                if (strlen(name) == 0) strcpy(name, m->name);
                printf("  Harga baru (sekarang: %.0f): ", m->price); scanf("%lf", &price); getchar();
                if (price <= 0) price = m->price;
                printf("  Kategori baru (sekarang: %d): ", m->category); scanf("%d", &cat); getchar();
                if (cat < 1 || cat > 3) cat = m->category;
                menuUpdate(id, name, price, cat);
                printf("  ✅ Menu ID:%d berhasil diupdate.\n", id);
            }
        }
        else if (pilih == 4) {
            printHeader(" HAPUS MENU");
            int id;
            printf("  ID menu yang dihapus: "); scanf("%d", &id); getchar();
            if (menuDelete(id)) printf("  ✅ Menu ID:%d dihapus.\n", id);
            else printf("  ⚠ ID tidak ditemukan.\n");
        }
        else if (pilih == 5) {
            printHeader(" PENCARIAN MENU");
            char prefix[MAX_NAME];
            printf("  Ketik nama/awalan menu: "); fgets(prefix, MAX_NAME, stdin);
            prefix[strcspn(prefix, "\n")] = 0;
            int hasil[50]; int n = trieSearchPrefix(prefix, hasil, 50);
            if (n == 0) { printf("  (Tidak ditemukan)\n"); }
            else {
                printf("  Ditemukan %d hasil:\n", n);
                for (int i = 0; i < n; i++) {
                    MenuItem *m = hashLookup(hasil[i]);
                    if (m) printf("  [ID:%d] %-30s Rp %.0f\n", m->id, m->name, m->price);
                }
            }
        }
        else if (pilih == 6) {
            printHeader(" MENU URUT HARGA (BST In-Order)");
            bstInOrder(bstRoot);
        }
        else if (pilih == 7) {
            printHeader(" FILTER RENTANG HARGA");
            double lo, hi;
            printf("  Harga minimum (Rp): "); scanf("%lf", &lo); getchar();
            printf("  Harga maksimum (Rp): "); scanf("%lf", &hi); getchar();
            printf("  Menu dengan harga Rp %.0f - Rp %.0f:\n", lo, hi);
            bstRangeSearch(bstRoot, lo, hi);
        }
        printf("\n");
        if (pilih != 0){
            printf(CYAN);
            printf("\n┌─────────────────────────────────────────────┐\n");
            printf(YELLOW);
            printf("│        Tekan ENTER untuk melanjutkan...     │\n");
            printf(CYAN);
            printf("└─────────────────────────────────────────────┘\n");
            printf(RESET);
            getchar();
        }
    } while (pilih != 0);
    clearScreen();
}

/* --- ORDER MANAGEMENT --- */
void orderManagement() {
    int pilih;
    do {
        clearScreen();
        printHeader("MANAJEMEN PESANAN");
        printf(YELLOW);
        printf("┌──────────────────────────────────────────────────────┐\n");
        printf("│ 1. Buat Pesanan Baru                                 │\n");
        printf("│ 2. Lihat Antrian Pesanan                             │\n");
        printf("│ 3. Proses Pembayaran                                 │\n");
        printf("│ 4. Riwayat Transaksi                                 │\n");
        printf("│ 0. Kembali                                           │\n");
        printf("└──────────────────────────────────────────────────────┘\n");
        printf(RESET);
        printf("  Pilihan: ");
        scanf("%d", &pilih); getchar();

        if (pilih == 1) {
            printHeader(" BUAT PESANAN BARU");
            char customer[MAX_NAME];
            printf("Nama pelanggan: "); fgets(customer, MAX_NAME, stdin);
            customer[strcspn(customer, "\n")] = 0;
            Order *o = newOrder(customer);

            char lanjut = 'y';
            while (lanjut == 'y' || lanjut == 'Y') {
                menuPrintAll();
                int mid, qty;
                printf("  Masukkan ID menu : "); scanf("%d", &mid); getchar();
                MenuItem *m = menuFindById(mid);
                if (!m) { printf("  ⚠ ID tidak valid.\n"); }
                else if (!m->available) { printf("  ⚠ Menu sedang habis.\n"); }
                else {
                    printf("  Jumlah           : "); scanf("%d", &qty); getchar();
                    if (qty <= 0) qty = 1;
                    if (o->item_count >= MAX_ITEMS) printf("  ⚠ Maksimal %d item.\n", MAX_ITEMS);
                    else {
                        OrderItem *oi = &o->items[o->item_count++];
                        oi->menu_id   = m->id;
                        strcpy(oi->menu_name, m->name);
                        oi->qty       = qty;
                        oi->subtotal  = m->price * qty;
                        o->total     += oi->subtotal;
                        printf(" ✅ Ditambahkan: %s x%d = Rp %.0f\n", m->name, qty, oi->subtotal);
                    }
                }
                printf("  Tambah item lagi? (y/n): "); scanf(" %c", &lanjut); getchar();
            }

            if (o->item_count == 0) { free(o); printf("  (Pesanan dibatalkan)\n"); }
            else {
                enqueue(o);
                printf("\n✅ Pesanan berhasil ditambahkan!\n");
                printf("Pesanan #%d untuk %s masuk antrian.\n", o->order_id, o->customer);
                printf("Total Belanja : Rp %.0f\n", o->total);
            }
        }
        else if (pilih == 2) {
            printHeader("ANTRIAN PESANAN (FIFO - Queue)");
            printf("  Total antrian: %d\n\n", orderQueue.size);
            queuePrint();
        }
        else if (pilih == 3) {
            Order *o = dequeue();
            if (!o) { printf("  ⚠ Antrian kosong.\n"); }
            else {
                printf("\n");
                printf("══════════════════════════════════════\n");
                printf("          🍽 STRUK PEMBAYARAN\n");
                printf("══════════════════════════════════════\n");

                printf("Order ID : #%d\n", o->order_id);
                printf("Customer : %s\n", o->customer);

                printf("--------------------------------------\n");

                for(int i=0;i<o->item_count;i++){
                    printf("%-20s x%-2d Rp %.0f\n",
                            o->items[i].menu_name, o->items[i].qty, o->items[i].subtotal);
                }

                printf("--------------------------------------\n");
                printf("TOTAL             : Rp %.0f\n", o->total);

                double bayar;
                printf("Uang dibayar (Rp) : "); scanf("%lf", &bayar); getchar();
                if (bayar >= o->total){
                    printf("KEMBALIAN         :  Rp %.0f\n", bayar - o->total);
                    stackPush(o);
                    free(o);
                    printf("✅ Pesanan selesai & disimpan ke riwayat.\n");}
                else{
                    printf("❌ Uang kurang!\n");
                    free(o);
                    ordersmanagement();
                } 
                    
            }
        }
        else if (pilih == 4) {
            printHeader("RIWAYAT TRANSAKSI (LIFO - Stack)");
            printf("  Total transaksi: %d\n\n", historyStack.size);
            stackPrint();
        }
        printf("\n");
        if (pilih != 0){
            printf(CYAN);
            printf("\n┌─────────────────────────────────────────────┐\n");
            printf(YELLOW);
            printf("│        Tekan ENTER untuk melanjutkan...     │\n");
            printf(CYAN);
            printf("└─────────────────────────────────────────────┘\n");
            printf(RESET);
            getchar();
        }
    } while (pilih != 0);
    clearScreen();
}

// Main function
int main() {

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    /* Inisialisasi semua struktur data */
    hashInit();
    queueInit();
    stackInit();

    printf("\n  Memuat data menu awal...\n");
    initSampleMenu();
    clearScreen();

    printf(CYAN);
    printf(
    "██████╗ ███████╗███████╗████████╗ █████╗ ██╗   ██╗██████╗  █████╗ ███╗   ██╗████████╗\n"
    "██╔══██╗██╔════╝██╔════╝╚══██╔══╝██╔══██╗██║   ██║██╔══██╗██╔══██╗████╗  ██║╚══██╔══╝\n"
    "██████╔╝█████╗  ███████╗   ██║   ███████║██║   ██║██████╔╝███████║██╔██╗ ██║   ██║\n"
    "██╔══██╗██╔══╝  ╚════██║   ██║   ██╔══██║██║   ██║██╔══██╗██╔══██║██║╚██╗██║   ██║\n"
    "██║  ██║███████╗███████║   ██║   ██║  ██║╚██████╔╝██║  ██║██║  ██║██║ ╚████║   ██║\n"
    "╚═╝  ╚═╝╚══════╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝ ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═══╝   ╚═╝\n");
    printf(RESET);

    int pilih;
    do {
        printHeader("  SISTEM MANAJEMEN KASIR RESTORAN");
        printf(GREEN);
        printf("┌──────────────────────────────────────────┐\n");
        printf("│    DASHBOARD                             │\n");
        printf("├──────────────────────────────────────────┤\n");
        printf("│ Total Menu     : %-23d │\n", countMenu());
        printf("│ Total Antrian  : %-23d │\n", orderQueue.size);
        printf("│ Riwayat Order  : %-23d │\n", historyStack.size);
        printf("└──────────────────────────────────────────┘\n");
        printf(RESET);
        printf(YELLOW);
        printf("┌────────────────────────────────────────────────────────┐\n");
        printf("│  1.  Manajemen Menu                                    │\n");
        printf("│  2.  Manajemen Pesanan                                 │\n");
        printf("│  0.  Keluar                                            │\n");
        printf("└────────────────────────────────────────────────────────┘\n");
        printf(RESET);
        printf("  Pilihan: ");
        scanf("%d", &pilih); getchar();

        if (pilih == 1) menuManagement();
        else if (pilih == 2) orderManagement();

    } while (pilih != 0);
    clearScreen();
    printf("\n  Terima kasih! Program selesai.\n\n");
    return 0;
}