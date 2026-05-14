

// ВОТ ЭТО В КОНЦЕ
struct header {
    size_t size;
    bool is_free;
    header *next;
    header *prev;
};

struct footer {
    size_t size;
    bool is_free;
};

void allocator_boundary_tags::add_to_free_list(header *block)
{
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    
    block->next = reinterpret_cast<header *>(meta->first_free_block);
    block->prev = nullptr;

    if (meta->first_free_block) {
        reinterpret_cast<header *>(meta->first_free_block)->prev = block;
    }

    meta->first_free_block = block;
}

void allocator_boundary_tags::remove_from_free_list(header *block)
{
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);

    if (meta->first_free_block == block) {
        meta->first_free_block = block->next;
    }

    if (block->prev) {
        block->prev->next = block->next;
    }
    if (block->next) {
        block->next->prev = block->prev;
    }

    block->next = nullptr;
    block->prev = nullptr;
}

bool allocator_boundary_tags::is_valid(void *at) const
{
    if (!at) return false;

    std::byte *cur_block_start = reinterpret_cast<std::byte *>(at) - occupied_block_metadata_size;

    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::byte *pool_start = reinterpret_cast<std::byte *>(_trusted_memory) + sizeof(allocator_metadata);
    std::byte *pool_end = pool_start + meta->total_pool_size;

    if (cur_block_start < pool_start || cur_block_start >= pool_end) {
        return false;
    }

    void *owner_ptr = *reinterpret_cast<void **>(cur_block_start + sizeof(header));
    
    return owner_ptr == this;
}

//======================================================================//
// ВСТАВКА ДЕСКРИПТОР ГРАНИЦ

void *allocator_boundary_tags::do_allocate_sm(size_t size)
{
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::lock_guard<std::mutex> lock(meta->sync);

    size_t total_needed = align_size(size + sizeof(header) + sizeof(footer) + sizeof(void *));
    
    header *target = nullptr;
    header *curr = reinterpret_cast<header *>(meta->first_free_block);

    while (curr) {
        if (curr->size >= total_needed) {
            target = curr;
            break;
        }
        curr = curr->next;
    }

    if (!target) throw std::bad_alloc();

    remove_from_free_list(target); 

    if (target->size >= total_needed + sizeof(header) + sizeof(footer) + sizeof(void *)) {
        size_t remaining_size = target->size - total_needed;
        target->size = total_needed;

        auto *next_h = reinterpret_cast<header *>(reinterpret_cast<std::byte *>(target) + total_needed);
        next_h->size = remaining_size;
        next_h->is_free = true;
        
        auto *next_f = reinterpret_cast<footer *>(reinterpret_cast<std::byte *>(next_h) + remaining_size - sizeof(footer));
        next_f->size = remaining_size;
        next_f->is_free = true;

        add_to_free_list(next_h);
    }

    target->is_free = false;
    
    *reinterpret_cast<void **>(reinterpret_cast<std::byte *>(target) + sizeof(header)) = this;

    auto *f = reinterpret_cast<footer *>(reinterpret_cast<std::byte *>(target) + target->size - sizeof(footer));
    f->size = target->size;
    f->is_free = false;

    return reinterpret_cast<std::byte *>(target) + sizeof(header) + sizeof(void *);
}









//======================================================================//
// УДАЛЕНИЕ ДЕСКРИПТОР ГРАНИЦ
void allocator_boundary_tags::do_deallocate_sm(void *at)
{
    if (!at) return;
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::lock_guard<std::mutex> lock(meta->sync);

    auto *h = reinterpret_cast<header *>(reinterpret_cast<std::byte *>(at) - sizeof(header) - sizeof(void *));
    
    header *next_h = reinterpret_cast<header *>(reinterpret_cast<std::byte *>(h) + h->size);
    if (is_valid(reinterpret_cast<std::byte *>(next_h) + sizeof(header) + sizeof(void *)) && next_h->is_free) {
        remove_from_free_list(next_h);
        h->size += next_h->size;
    }

    footer *prev_f = reinterpret_cast<footer *>(reinterpret_cast<std::byte *>(h) - sizeof(footer));
    if (is_valid(reinterpret_cast<std::byte *>(h) - sizeof(footer) - sizeof(void *)) && prev_f->is_free) {
        header *prev_h = reinterpret_cast<header *>(reinterpret_cast<std::byte *>(h) - prev_f->size);
        remove_from_free_list(prev_h);
        prev_h->size += h->size;
        h = prev_h;
    }

    h->is_free = true;
    auto *f = reinterpret_cast<footer *>(reinterpret_cast<std::byte *>(h) + h->size - sizeof(footer));
    f->size = h->size;
    f->is_free = true;

    add_to_free_list(h);
}