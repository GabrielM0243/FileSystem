#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>

#define BLOCK_SIZE 256
#define FILENAME_SIZE 56
#define USERNAME_SIZE 40

typedef uint32_t block_no_t;
typedef uint32_t dabpt_no_t;

struct SuperBlock{
    char fs_name[16];
    uint32_t total_blocks;
    uint32_t fnt_entries;
    uint32_t fnt_blocks;
    uint32_t dabpt_entries;
    uint32_t dabpt_blocks;
    uint32_t bpt_entries;
    uint32_t bpt_blocks;
    uint32_t data_start;
    uint32_t free_bitmap_offset;
    uint32_t used_blocks;
};
typedef struct SuperBlock superblock_t;

struct FileNameTableEntry{
    char file_name[FILENAME_SIZE];
    uint32_t dabpt_index;
};
typedef struct FileNameTableEntry fnt_entry_t;

struct DABPTEntry{
   uint32_t size;
   uint32_t timestamp;
   uint32_t reserved;
   
   char user_name[USERNAME_SIZE];
   uint32_t first_bpt_block;
   uint32_t link_count;
};
typedef struct DABPTEntry dabpt_entry_t;

struct BlockPointerTable{
    uint32_t ptrs[8];
};
typedef struct BlockPointerTable bpt_t;

//Method prototypes
void do_create_fs();
void do_format_fs();
void do_save_fs();
void do_open_fs();
void do_list();
void do_remove_file();
void do_rename_file();
void do_put_file();
void do_get_file();
void do_get_user_name();
void do_link_unlink();

uint8_t* block_ptr(block_no_t block_num);
block_no_t fnt_start();
block_no_t dabpt_start();
block_no_t bpt_start();
block_no_t data_start_block();
fnt_entry_t* fnt_entry_ptr(uint32_t idx);
dabpt_entry_t* dabpt_entry_ptr(uint32_t idx);
bpt_t* bpt_entry_ptr(uint32_t idx);
uint8_t* data_block_ptr(uint32_t idx);
uint8_t* bitmap_free_ptr();
void set_block_used(block_no_t block, bool used);
bool is_block_used_abs(block_no_t block);
block_no_t alloc_data_block();
void free_block(block_no_t block);
block_no_t data_block_to_block_num(block_no_t idx);
fnt_entry_t* find_free_fnt_entry();
fnt_entry_t* find_fnt_by_name(char* name);
void read_dabpt(dabpt_no_t idx, dabpt_entry_t* tmp);
void write_dabpt(dabpt_no_t idx, const dabpt_entry_t* n);
dabpt_entry_t* find_free_dabpt();
bpt_t* find_free_bpt(int* index_holder);


//Global variables
static uint8_t *disk = NULL;
static superblock_t sb;
static char curr_user[USERNAME_SIZE + 1] = "root";

static char result[4096] = "";


int main(){
    bool is_quit = false;
    while(!is_quit){
        printf("Command | Function\n");
        printf("------------------\n");
        printf("C       | Create File System\n");
        printf("F       | Format File System\n");
        printf("S       | Save File System\n");
        printf("O       | Open File System\n");
        printf("L       | List Current File System\n");
        printf("R       | Remove A File\n");
        printf("N       | Rename a file\n");
        printf("P       | Put A File From Host OS Into File System\n");
        printf("G       | Get A File And Put It Onto Host OS\n");
        printf("U       | Set User Name\n");
        printf("K       | Link Or Unlink Files\n");
        printf("Q       | Quit OS\n");
        printf("%s\n", result);
        strcpy(result, "");



        char line[32];
        if(!fgets(line, sizeof(line), stdin))
        break;

        char input = line[0];
        switch (input)
        {
        case 'C':
        case 'c':
            do_create_fs();
            break;
        case 'F':
        case 'f':
            do_format_fs();
            break;
        case 'S':
        case 's':
            do_save_fs();
            break;
        case 'O':
        case 'o':
            do_open_fs();
            break;
        case 'L':
        case 'l':
            do_list();
            break;
        case 'R':
        case 'r':
            do_remove_file();
            break;
        case 'N':
        case 'n':
            do_rename_file();
            break;
        case 'P':
        case 'p':
            do_put_file();
            break;
        case 'G':
        case 'g':
            do_get_file();
            break;
        case 'U':
        case 'u':
            do_get_user_name();
            break;
        case 'K':
        case 'k':
            do_link_unlink();
            break;
        case 'Q':
        case 'q':
            is_quit = true;
            break;
        default:
            break;
        }
    }
}

//Direct function commands

void do_create_fs(){
    printf("How many blocks of size 256 bytes do you want?\n");
    int num_blocks;
    scanf("%d", &num_blocks);
    printf("What do you want to name the file system?\n");
    char fs_name[16];
    scanf("%15s", fs_name);

    disk = malloc(num_blocks * BLOCK_SIZE);
    strncpy(sb.fs_name, fs_name, 15);    //File system name
    sb.total_blocks = num_blocks;        //Total blocks
    sb.fnt_entries = 0;                  //fnt_entries
    sb.fnt_blocks = 0;                   //fnt_blocks
    sb.dabpt_entries = 0;                //dabpt_entries
    sb.dabpt_blocks = 0;                 //dabpt_blocks
    sb.bpt_blocks = 10;
    sb.data_start = 1 + sb.bpt_blocks;   //data_start
    sb.free_bitmap_offset = 0;           //bitmap_offset
    sb.used_blocks = 0;                  //used_blocks

    strcat(result, "Created\n");
}

void do_format_fs(){
    int filenames, dabpt_entries;

    printf("Number of filenames?\n");
    scanf("%d", &filenames);

    printf("Number of DABPT entries?\n");
    scanf("%d", &dabpt_entries);

    sb.fnt_entries = filenames;
    sb.dabpt_entries = dabpt_entries;

    sb.fnt_blocks = (filenames * sizeof(fnt_entry_t) + BLOCK_SIZE - 1) / BLOCK_SIZE;
    sb.dabpt_blocks = (dabpt_entries * sizeof(dabpt_entry_t) + BLOCK_SIZE - 1) / BLOCK_SIZE;

    sb.bpt_entries = dabpt_entries * 4;
    sb.bpt_blocks = (sb.bpt_entries * sizeof(bpt_t) + BLOCK_SIZE - 1) / BLOCK_SIZE; // simple fixed size

    sb.data_start = 1 + sb.fnt_blocks + sb.dabpt_blocks + sb.bpt_blocks;

    sb.free_bitmap_offset = sizeof(superblock_t);

    memset(disk, 0, sb.total_blocks * BLOCK_SIZE);

    memcpy(block_ptr(0), &sb, sizeof(sb));

    strcat(result, "Formatted\n");
}

void do_save_fs(){
    char name[64];
    printf("Save filename?\n");
    scanf("%s", name);

    FILE *f = fopen(name, "wb");
    fwrite(disk, BLOCK_SIZE, sb.total_blocks, f);
    fclose(f);

    strcat(result, "Saved\n");
}

void do_open_fs(){
    char name[64];
    printf("Open filename?\n");
    scanf("%s", name);

    FILE *f = fopen(name, "rb");
    fread(&sb, sizeof(sb), 1, f);

    disk = malloc(sb.total_blocks * BLOCK_SIZE);

    fseek(f, 0, SEEK_SET);
    fread(disk, BLOCK_SIZE, sb.total_blocks, f);

    fclose(f);

    strcat(result, "Opened\n");
}

void do_list(){
    strcat(result, "Files:\n");

    for(int i = 0; i < sb.fnt_entries; i++){
        fnt_entry_t *e = fnt_entry_ptr(i);
        if(strlen(e->file_name) == 0) continue;

        dabpt_entry_t d;
        read_dabpt(e->dabpt_index, &d);

        char tmp[256];
        sprintf(tmp, "%s | size=%u | user=%s | links=%u\n",
               e->file_name, d.size, d.user_name, d.link_count);

        strcat(result, tmp);
    }
}

void do_remove_file(){
    char name[64];
    printf("File to remove?\n");
    scanf("%s", name);

    fnt_entry_t *e = find_fnt_by_name(name);
    if(!e){
        printf("Not found.\n");
        return;
    }

    dabpt_entry_t d;
    read_dabpt(e->dabpt_index, &d);

    if(--d.link_count == 0){
        free_block(d.first_bpt_block);
    }

    write_dabpt(e->dabpt_index, &d);

    memset(e->file_name, 0, FILENAME_SIZE);

    strcat(result, "Removed\n");
}

void do_rename_file(){
    char oldn[FILENAME_SIZE + 1], newn[FILENAME_SIZE + 1];

    printf("Old name?\n");
    scanf("%s", oldn);

    printf("New name?\n");
    scanf("%s", newn);

    fnt_entry_t *e = find_fnt_by_name(oldn);
    if(!e){
        printf("Not found.\n");
        return;
    }

    strncpy(e->file_name, newn, FILENAME_SIZE);
    strcat(result, "Renamed\n");
}

void do_put_file(){
        char host[128];
    printf("Host file?\n");
    scanf("%s", host);

    FILE *f = fopen(host, "rb");
    if(!f){
        strcat(result, "Cannot open\n");
        return;
    }

    fseek(f, 0, SEEK_END);
    int size = ftell(f);
    rewind(f);

    uint8_t *buf = malloc(size);
    fread(buf, 1, size, f);
    fclose(f);

    fnt_entry_t *e = find_free_fnt_entry();
    strncpy(e->file_name, host, FILENAME_SIZE);
    e->dabpt_index = sb.dabpt_entries++;

    dabpt_entry_t d = {0};
    d.size = size;
    d.timestamp = time(NULL);
    strcpy(d.user_name, curr_user);
    d.link_count = 1;

    block_no_t blocks_needed = (size + BLOCK_SIZE - 1) / BLOCK_SIZE;

    dabpt_entry_t* data_blk_ptr = find_free_dabpt();
    if(data_blk_ptr == NULL){
        strcat(result, "dabpt full\n");
        free(buf);
        return;
    }

    int idx_holder;
    bpt_t* first_bpt = find_free_bpt(&idx_holder);
    if(first_bpt == NULL){
        strcat(result, "bpt full\n");
        free(buf);
        return;
    }

    bpt_t* prev_bpt = first_bpt;
    for(int i = 1; i < blocks_needed / 7; i++){
        int idx_holder_2;
        bpt_t* next_bpt = find_free_bpt(&idx_holder_2);
        if(next_bpt == NULL){
            strcat(result, "bpt full\n");
            free(buf);
            return;
        }
        prev_bpt->ptrs[7] = (uint8_t)idx_holder_2;
        prev_bpt = next_bpt;
    }
    
    bpt_t* curr_bpt = first_bpt;
    for(int i = 0; i < blocks_needed; i++){
        block_no_t data_blk = alloc_data_block();

        if(data_blk == (block_no_t)-1){
            strcat(result, "Data blocks full");
            free(buf);
            return;
        }

        memcpy(block_ptr(data_block_to_block_num(data_blk)), buf + i * BLOCK_SIZE, BLOCK_SIZE);

        curr_bpt->ptrs[i%7] = data_blk;
    }

    d.first_bpt_block = (block_no_t)idx_holder;

    write_dabpt(e->dabpt_index, &d);

    free(buf);

    strcat(result, "stored");
}

void do_get_file(){
    char name[64];
    printf("File to get?\n");
    scanf("%s", name);

    fnt_entry_t *e = find_fnt_by_name(name);
    if(!e){
        strcat(result, "Not found");
        return;
    }

    dabpt_entry_t d;
    read_dabpt(e->dabpt_index, &d);

    FILE *f = fopen(name, "wb");
    fwrite(data_block_ptr(0), 1, d.size, f);
    fclose(f);

    strcat(result, "Extracted\n");
}

void do_get_user_name(){
    printf("User name?\n");
    scanf("%s", curr_user);
}

void do_link_unlink(){
    char name[64];
    printf("File?\n");
    scanf("%s", name);

    fnt_entry_t *e = find_fnt_by_name(name);
    if(!e){
        strcat(result, "Not found\n");
        return;
    }

    dabpt_entry_t d;
    read_dabpt(e->dabpt_index, &d);

    printf("1=link 0=unlink?\n");
    int op;
    scanf("%d", &op);

    if(op) d.link_count++;
    else if(d.link_count > 0) d.link_count--;

    write_dabpt(e->dabpt_index, &d);
}


//Helper functions

//Gives a pointer to a block at block_num
uint8_t* block_ptr(block_no_t block_num){
    return disk + (block_num * BLOCK_SIZE);
}

block_no_t fnt_start(){
    return 1;
}

block_no_t dabpt_start(){
    return 1 + sb.fnt_blocks;
}

block_no_t bpt_start(){
    return dabpt_start() + sb.dabpt_blocks;
}

block_no_t data_start_block(){
    return sb.data_start;
}

fnt_entry_t* fnt_entry_ptr(uint32_t idx){
    uint32_t byte_offset = idx * sizeof(fnt_entry_t);
    return (fnt_entry_t*)(block_ptr(fnt_start()) + byte_offset);
}

dabpt_entry_t* dabpt_entry_ptr(uint32_t idx){
    uint32_t byte_offset = idx * sizeof(dabpt_entry_t);
    return (dabpt_entry_t*)(block_ptr(dabpt_start()) + byte_offset);
}

bpt_t* bpt_entry_ptr(uint32_t idx){
    uint32_t byte_offset = idx * sizeof(bpt_t);
    return (bpt_t*)(block_ptr(bpt_start()) + byte_offset);
}

uint8_t* data_block_ptr(uint32_t idx){
    return block_ptr(data_start_block() + idx);
}

uint8_t* bitmap_free_ptr(){
    return block_ptr(0) + sizeof(superblock_t);
}

void set_block_used(block_no_t block, bool used){
    uint8_t *bitmap = bitmap_free_ptr();

    uint32_t byte = block / 8;
    uint32_t bit  = block % 8;

    if(used)
        bitmap[byte] |= (1 << bit);
    else
        bitmap[byte] &= ~(1 << bit);
}

bool is_block_used_abs(block_no_t block){
    uint8_t *bitmap = bitmap_free_ptr();

    uint32_t byte = block / 8;
    uint32_t bit  = block % 8;

    return (bitmap[byte] & (1 << bit)) != 0;
}

block_no_t alloc_data_block(){
    for(block_no_t i = 0; i < sb.total_blocks; i++){
        if(!is_block_used_abs(i)){
            set_block_used(i, true);
            return i;
        }
    }
    return (block_no_t)-1;
}

void free_block(block_no_t block){
    set_block_used(block, false);
}

block_no_t data_block_to_block_num(block_no_t idx){
    return (block_no_t)(sb.data_start + idx);
}

fnt_entry_t* find_free_fnt_entry(){
    for(uint32_t i = 0; i < sb.fnt_entries; i++){
        fnt_entry_t *e = fnt_entry_ptr(i);
        if(e->file_name[0] == 0)
            return e;
    }
    return NULL;
}

bpt_t* find_free_bpt(int* index_holder){
    for(uint32_t i = 0; i < sb.bpt_entries; i++){
        bpt_t *b = bpt_entry_ptr(i);
        if(b->ptrs[0] == 0){
            if(index_holder != NULL) *index_holder = i;
            return b;
        }
    }
    return NULL;
}

fnt_entry_t* find_fnt_by_name(char* name){
    for(uint32_t i = 0; i < sb.fnt_entries; i++){
        fnt_entry_t *e = fnt_entry_ptr(i);
        if(strcmp(e->file_name, name) == 0)
            return e;
    }
    return NULL;
}

void read_dabpt(dabpt_no_t idx, dabpt_entry_t* tmp){
    *tmp = *dabpt_entry_ptr(idx);
}

void write_dabpt(dabpt_no_t idx, const dabpt_entry_t* n){
    *dabpt_entry_ptr(idx) = *n;
}

dabpt_entry_t* find_free_dabpt(){
    for(uint32_t i = 0; i < sb.dabpt_entries; i++){
        dabpt_entry_t *d = dabpt_entry_ptr(i);
        if(d->link_count == 0)
            return d;
    }
    return NULL;
}