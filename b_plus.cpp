

// В КОНЦЕ

struct bptree_node_base {
    bool _is_terminate;
    bptree_node_base() noexcept;
    virtual ~bptree_node_base() = default;
};


struct bptree_node_term : public bptree_node_base {
    bptree_node_term *_next;
    boost::container::static_vector<tree_data_type, maximum_keys_in_node + 1> _data;
    bptree_node_term() noexcept;
};

struct bptree_node_middle : public bptree_node_base {
    boost::container::static_vector<tkey, maximum_keys_in_node + 1> _keys;
    boost::container::static_vector<bptree_node_base *, maximum_keys_in_node + 2> _pointers;
    bptree_node_middle() noexcept;
};









//============================================================//
// ПОИСК В Б ПЛЮС

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BP_tree<tkey, tvalue, compare, t>::bptree_node_term *
BP_tree<tkey, tvalue, compare, t>::find_leaf(const tkey &key) const {
    if (_root == nullptr) {
        return nullptr;
    }


    bptree_node_base *cur = _root;
    while (!cur->_is_terminate) {
        auto *middle_node = static_cast<bptree_node_middle *>(cur);
        size_t i;


        for (i = 0; i < middle_node->_keys.size(); ++i) {
            if (compare_keys(key, middle_node->_keys[i])) {
                break;
            }
        }


        cur = middle_node->_pointers[i];
    }


    return static_cast<bptree_node_term *>(cur);
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BP_tree<tkey, tvalue, compare, t>::bptree_const_iterator BP_tree<tkey, tvalue, compare, t>::find(const tkey &key) const {
    if (empty()) {
        return end();
    }


    bptree_node_term *leaf = find_leaf(key);


    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, key) && !compare_keys(key, leaf->_data[i].first)) {
            return bptree_const_iterator(leaf, i);
        }
    }


    return end();
}









//============================================================//
// ВСТАВКА В Б ПЛЮС



template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::pair<typename BP_tree<tkey, tvalue, compare, t>::bptree_iterator, bool> BP_tree<tkey, tvalue, compare, t>::insert(tree_data_type &&data) {
    if (_root == nullptr) {
        _root = new bptree_node_term();
        static_cast<bptree_node_term *>(_root)->_data.push_back(std::move(data));
        _size = 1;
        return {bptree_iterator(static_cast<bptree_node_term *>(_root), 0), true};
    }


    bptree_node_term *leaf = find_leaf(data.first);


    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, data.first) && !compare_keys(data.first, leaf->_data[i].first)) {
            return {bptree_iterator(leaf, i), false};
        }
    }
    size_t pos = 0;
    while (pos < leaf->_data.size() && compare_keys(leaf->_data[pos].first, data.first)) {
        ++pos;
    }
    leaf->_data.insert(leaf->_data.begin() + pos, std::move(data));
    ++_size;
    if (leaf->_data.size() > maximum_keys_in_node) {
        split_node(leaf);
    }


    return {bptree_iterator(leaf, pos), true};
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::vector<bptree_node_middle*> BP_tree<tkey, tvalue, compare, t>::find_path(const tkey &key) {
    std::vector<bptree_node_middle*> path;
    bptree_node_base *cur = _root;
    while (cur && !cur->_is_terminate) {
        auto *mid = static_cast<bptree_node_middle *>(cur);
        path.push_back(mid);
        size_t i = 0;
        while (i < mid->_keys.size() && !compare_keys(key, mid->_keys[i])) ++i;
        cur = mid->_pointers[i];
    }
    return path;
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BP_tree<tkey, tvalue, compare, t>::split_node(bptree_node_base *node) {
    // Получаем ключ для поиска пути (первый ключ в узле)
    tkey search_key = node->_is_terminate ? 
        static_cast<bptree_node_term*>(node)->_data[0].first : 
        static_cast<bptree_node_middle*>(node)->_keys[0];

    std::vector<bptree_node_middle*> path = find_path(search_key);

    if (node == _root) {
        auto *new_root = new bptree_node_middle();
        new_root->_pointers.push_back(node);
        _root = new_root;
        path.push_back(new_root);
    }

    bptree_node_middle *parent = path.back();
    path.pop_back();

    if (node->_is_terminate) {
        auto *leaf = static_cast<bptree_node_term *>(node);
        auto *new_leaf = new bptree_node_term();
        size_t mid = leaf->_data.size() / 2;

        for (size_t i = mid; i < leaf->_data.size(); ++i)
            new_leaf->_data.push_back(std::move(leaf->_data[i]));
        leaf->_data.erase(leaf->_data.begin() + mid, leaf->_data.end());

        new_leaf->_next = leaf->_next;
        leaf->_next = new_leaf;

        insert_into_parent(path, parent, new_leaf->_data[0].first, new_leaf);
    } else {
        auto *middle = static_cast<bptree_node_middle *>(node);
        auto *new_middle = new bptree_node_middle();
        size_t mid = middle->_keys.size() / 2;
        tkey up_key = middle->_keys[mid];

        for (size_t i = mid + 1; i < middle->_keys.size(); ++i)
            new_middle->_keys.push_back(std::move(middle->_keys[i]));
        for (size_t i = mid + 1; i < middle->_pointers.size(); ++i)
            new_middle->_pointers.push_back(middle->_pointers[i]);

        middle->_keys.erase(middle->_keys.begin() + mid, middle->_keys.end());
        middle->_pointers.erase(middle->_pointers.begin() + mid + 1, middle->_pointers.end());

        insert_into_parent(path, parent, up_key, new_middle);
    }
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BP_tree<tkey, tvalue, compare, t>::insert_into_parent(std::vector<bptree_node_middle*>& path, bptree_node_middle* parent, const tkey& key, bptree_node_base* child) {
    size_t pos = 0;
    while (pos < parent->_keys.size() && compare_keys(parent->_keys[pos], key)) pos++;
    
    parent->_keys.insert(parent->_keys.begin() + pos, key);
    parent->_pointers.insert(parent->_pointers.begin() + pos + 1, child);

    if (parent->_keys.size() > maximum_keys_in_node) {
        split_node(parent);
    }
}









//============================================================//
// УДАЛЕНИЕ В Б ПЛЮС


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BP_tree<tkey, tvalue, compare, t>::bptree_iterator
BP_tree<tkey, tvalue, compare, t>::erase(const tkey &key) {
    if (empty()) {
        return end();
    }


    bptree_node_term *leaf = find_leaf(key);


    size_t pos = 0;
    bool found = false;


    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, key) && !compare_keys(key, leaf->_data[i].first)) {
            pos = i;
            found = true;
            break;
        }
    }


    if (!found) {
        return end();
    }


    bptree_iterator next_it;
    if (pos + 1 < leaf->_data.size()) {
        next_it = bptree_iterator(leaf, pos + 1);
    } else if (leaf->_next != nullptr) {
        next_it = bptree_iterator(leaf->_next, 0);
    } else {
        next_it = end();
    }


    leaf->_data.erase(leaf->_data.begin() + pos);
    --_size;


    if (leaf != _root && leaf->_data.size() < minimum_keys_in_node) {
        rebalance_after_delete(leaf);
    }


    return next_it;
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BP_tree<tkey, tvalue, compare, t>::rebalance_after_delete(bptree_node_base *node) {
    if (node == _root) {
        if (!node->_is_terminate) {
            auto* mid = static_cast<bptree_node_middle*>(node);
            if (mid->_keys.empty()) {
                _root = mid->_pointers[0];
                delete mid;
            }
        }
        return;
    }


    tkey search_key = get_any_key_from_node(node); 
    std::vector<bptree_node_middle*> path = find_path(search_key);
    bptree_node_middle* parent = path.back();

    size_t idx = 0;
    while (idx < parent->_pointers.size() && parent->_pointers[idx] != node) idx++;

    if (idx > 0) {
        auto* left_sibling = parent->_pointers[idx - 1];
        if (get_size(left_sibling) > minimum_keys_in_node) {
            borrow_from_left(left_sibling, node, parent, idx - 1);
            return;
        }
    }

    if (idx + 1 < parent->_pointers.size()) {
        auto* right_sibling = parent->_pointers[idx + 1];
        if (get_size(right_sibling) > minimum_keys_in_node) {
            borrow_from_right(right_sibling, node, parent, idx);
            return;
        }
    }

    if (idx > 0) {
        auto* left_sibling = parent->_pointers[idx - 1];
        merge_nodes(left_sibling, node, parent, idx - 1);
    } else {
        auto* right_sibling = parent->_pointers[idx + 1];
        merge_nodes(node, right_sibling, parent, idx);
    }

    if (parent->_keys.size() < minimum_keys_in_node) {
        rebalance_after_delete(parent); 
    }
}








//============================================================//
// ДИАПАЗОННЫЙ ПОИСК В Б ПЛЮС

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::vector<tree_data_type> BP_tree<tkey, tvalue, compare, t>::find_range(const tkey &key_start, const tkey &key_end) const {
    std::vector<tree_data_type> result;

    if (empty()) {
        return result;
    }

    bptree_node_term *current_leaf = find_leaf(key_start);

    bool keep_searching = true;
    while (current_leaf && keep_searching) {
        for (size_t i = 0; i < current_leaf->_data.size(); ++i) {
            const tkey &current_key = current_leaf->_data[i].first;

            if (compare_keys(key_end, current_key)) {
                keep_searching = false;
                break;
            }

            if (!compare_keys(current_key, key_start)) {
                result.push_back(current_leaf->_data[i]);
            }
        }

        current_leaf = current_leaf->_next;
    }

    return result;
}