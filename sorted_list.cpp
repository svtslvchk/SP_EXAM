


// ВОТ ЭТО БЕГЛО В КОНЦЕ

struct allocator_metadata {
    std::pmr::memory_resource *parent_allocator;
    allocator_with_fit_mode::fit_mode fit_mode;
    size_t total_size;
    std::mutex sync;
    void *first_free_block;
};

struct block_metadata {
    size_t size;
    void *next_free;
};




//======================================================================//
// ВСТАВКА СОРТЕД ЛИСТ

void *allocator_sorted_list::do_allocate_sm(size_t size)
{
    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::lock_guard<std::mutex> lock(meta->sync);

    size_t requested_total = align_size(size + sizeof(block_metadata));
    size_t block_ndr_sz = align_size(sizeof(block_metadata));
    block_metadata *prev = nullptr;
    block_metadata *cur = reinterpret_cast<block_metadata *>(meta->first_free_block);
    block_metadata *target = nullptr;
    block_metadata *target_prev = nullptr;

    while (cur) {
        if (cur->size >= requested_total) {
            if (meta->fit_mode == fit_mode::first_fit) {
                target = cur;
                target_prev = prev;
                break;
            } else if (meta->fit_mode == fit_mode::the_best_fit) {
                if (!target || cur->size < target->size) {
                    target = cur;
                    target_prev = prev;
                }
            } else if (meta->fit_mode == fit_mode::the_worst_fit) {
                if (!target || cur->size > target->size) {
                    target = cur;
                    target_prev = prev;
                }
            }
        }

        prev = cur;
        cur = reinterpret_cast<block_metadata *>(cur->next_free);
    }

    if (!target) {
        throw std::bad_alloc();
    }

    if (target->size >= requested_total + block_ndr_sz) {
        size_t remaining_size = target->size - requested_total;
        auto *new_free_block = reinterpret_cast<block_metadata *>(reinterpret_cast<std::byte *>(target) + requested_total);
        new_free_block->size = remaining_size;
        new_free_block->next_free = target->next_free;

        if (target_prev) {
            target_prev->next_free = new_free_block;
        } else {
            meta->first_free_block = new_free_block;
        }

        target->size = requested_total;
    } else {
        if (target_prev) {
            target_prev->next_free = target->next_free;
        } else {
            meta->first_free_block = target->next_free;
        }
    }

    target->next_free = nullptr;
    return reinterpret_cast<std::byte *>(target) + block_ndr_sz;
}








//======================================================================//
// УДАЛЕНИЕ СОРТЕД ЛИСТ

void allocator_sorted_list::do_deallocate_sm(void *at)
{
    if (!at) {
        return;
    }

    auto *meta = reinterpret_cast<allocator_metadata *>(_trusted_memory);
    std::lock_guard<std::mutex> lock(meta->sync);

    std::byte *at_ptr = static_cast<std::byte *>(at);
    std::byte *pool_start = reinterpret_cast<std::byte *>(_trusted_memory) + align_size(sizeof(allocator_metadata));
    std::byte *pool_end = reinterpret_cast<std::byte *>(_trusted_memory) + meta->total_size;

    if (at_ptr < pool_start || at_ptr >= pool_end) {
        throw std::logic_error();
    }

    std::byte *curr_scan = pool_start;
    bool valid_pointer = false;
    size_t block_ndr_sz = align_size(sizeof(block_metadata));
    while (curr_scan < pool_end) {
        auto *block = reinterpret_cast<block_metadata *>(curr_scan);
        void *valid_data_start = curr_scan + block_ndr_sz; 

        if (valid_data_start == at) {
            valid_pointer = true;
            break;
        }
        if (valid_data_start > at) {
            break;
        }

        curr_scan += block->size;
    }

    if (!valid_pointer) {
        throw std::logic_error();
    }
    
    auto *block_to_free = reinterpret_cast<block_metadata *>(
        reinterpret_cast<std::byte *>(at) - align_size(sizeof(block_metadata))
    );

    block_metadata *prev = nullptr;
    block_metadata *cur = reinterpret_cast<block_metadata *>(meta->first_free_block);

    while (cur && cur < block_to_free) {
        prev = cur;
        cur = reinterpret_cast<block_metadata *>(cur->next_free);
    }

    block_to_free->next_free = cur;
    if (prev) {
        prev->next_free = block_to_free;
    } else {
        meta->first_free_block = block_to_free;
    }

    if (cur && reinterpret_cast<std::byte *>(block_to_free) + block_to_free->size == reinterpret_cast<std::byte *>(cur)) {
        block_to_free->size += cur->size;
        block_to_free->next_free = cur->next_free;
    }

    if (prev && reinterpret_cast<std::byte *>(prev) + prev->size == reinterpret_cast<std::byte *>(block_to_free)) {
        prev->size += block_to_free->size;
        prev->next_free = block_to_free->next_free;
    }
}