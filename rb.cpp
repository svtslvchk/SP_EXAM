

// ВОТ ЭТО В КОНЦЕ


struct allocator_metadata {
    free_block_node *tree_root;   
    std::mutex sync;              
    size_t total_pool_size;       
    void *pool_start;         
    fit_mode mode;      
};


enum class color { red, black };

struct block_header {
    size_t size;
    bool is_free;
    block_header *phys_next; 
    block_header *phys_prev; 
};

struct free_block_node {
    block_header header;
    free_block_node *left;
    free_block_node *right;
    free_block_node *parent;
    color node_color;
};

struct occupied_block_node {
    block_header header;
    void *allocator_this; 
};







//================================================================//
// ВСТАВКА КЧД


void *allocator_rb::do_allocate_sm(size_t size) {
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::lock_guard<std::mutex> lock(meta->sync);

    size_t total_needed = align_size(size + sizeof(occupied_block_node));
    if (total_needed < sizeof(free_block_node)) total_needed = sizeof(free_block_node);

    free_block_node *target = find_best_fit_in_tree(meta->tree_root, total_needed);
    if (!target) throw std::bad_alloc();

    remove_from_tree(meta->tree_root, target);

    if (target->header.size >= total_needed + sizeof(free_block_node)) {
        size_t remaining_size = target->header.size - total_needed;
        target->header.size = total_needed;

        auto *next_h = reinterpret_cast<block_header *>(reinterpret_cast<std::byte *>(target) + total_needed);
        next_h->size = remaining_size;
        next_h->is_free = true;
        
        next_h->phys_next = target->header.phys_next;
        if (next_h->phys_next) next_h->phys_next->phys_prev = next_h;
        next_h->phys_prev = &(target->header);
        target->header.phys_next = next_h;

        insert_into_tree(meta->tree_root, reinterpret_cast<free_block_node *>(next_h));
    }

    target->header.is_free = false;
    auto *ptr_pos = reinterpret_cast<occupied_block_node *>(target);
    ptr_pos->allocator_this = this;

    return reinterpret_cast<std::byte *>(ptr_pos) + sizeof(occupied_block_node);
}








//================================================================//
// УДАЛЕНИЕ КЧД


void allocator_boss::do_deallocate_sm(void *at) {
    if (!at) return;
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::lock_guard<std::mutex> lock(meta->sync);

    auto *owner_ptr = reinterpret_cast<occupied_block_node *>(reinterpret_cast<std::byte *>(at) - sizeof(occupied_block_node));
    
    if (owner_ptr->allocator_this != this) {
        throw std::runtime_error();
    }

    block_header *curr = &(occ->header);
    

    block_header *next = curr->phys_next;
    if (next && next->is_free) {
        remove_from_tree(meta->tree_root, reinterpret_cast<free_block_node *>(next));
        curr->size += next->size;
        curr->phys_next = next->phys_next;
        if (curr->phys_next) curr->phys_next->phys_prev = curr;
    }

    block_header *prev = curr->phys_prev;
    if (prev && prev->is_free) {
        remove_from_tree(meta->tree_root, reinterpret_cast<free_block_node *>(prev));
        prev->size += curr->size;
        prev->phys_next = curr->phys_next;
        if (prev->phys_next) prev->phys_next->phys_prev = prev;
        curr = prev; 
    }

    curr->is_free = true;
    insert_into_tree(meta->tree_root, reinterpret_cast<free_block_node *>(curr));
}