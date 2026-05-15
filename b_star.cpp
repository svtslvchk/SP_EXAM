

//============================================================//
// ПОИСК В Б СТАР


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BP_tree<tkey, tvalue, compare, t>::bptree_iterator
BP_tree<tkey, tvalue, compare, t>::find(const tkey& key) {
    if (empty()) return end();

    bptree_node_term* leaf = find_leaf(key);

    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, key) && !compare_keys(key, leaf->_data[i].first)) {
            return bptree_iterator(leaf, i);
        }

        if (compare_keys(key, leaf->_data[i].first)) break;
    }

    return end();
}










//============================================================//
// ВСТАВКА В Б СТАР



template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::pair<typename BStar_tree<tkey, tvalue, compare, t>::iterator, bool>
BStar_tree<tkey, tvalue, compare, t>::insert(tree_data_type&& data) {
    if (_root == nullptr) {
        _root = new bstar_node_term();
        static_cast<bstar_node_term*>(_root)->_data.push_back(std::move(data));
        _size = 1;
        return { iterator(static_cast<bstar_node_term*>(_root), 0), true };
    }

    std::vector<bstar_node_middle*> path;
    bstar_node_term* leaf = find_leaf_with_path(data.first, path);

    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, data.first) && !compare_keys(data.first, leaf->_data[i].first)) {
            return { iterator(leaf, i), false };
        }
    }

    size_t pos = 0;
    while (pos < leaf->_data.size() && compare_keys(leaf->_data[pos].first, data.first)) {
        ++pos;
    }
    leaf->_data.insert(leaf->_data.begin() + pos, std::move(data));
    _size++;

    if (leaf->_data.size() > maximum_keys_in_node) {
        redistribute_or_split(leaf, path);
    }

    return { find(data.first), true };
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BStar_tree<tkey, tvalue, compare, t>::redistribute_or_split(bstar_node_term* node, std::vector<bstar_node_middle*>& path) {
    if (node == _root) {
        split_root();
        return;
    }

    bstar_node_middle* parent = path.back();
    size_t idx = get_node_index(parent, node);

    if (idx + 1 < parent->_pointers.size()) {
        auto* right = static_cast<bstar_node_term*>(parent->_pointers[idx + 1]);
        if (right->_data.size() < maximum_keys_in_node) {
            rotate_right(node, right, parent, idx);
            return;
        }
    }

    if (idx > 0) {
        auto* left = static_cast<bstar_node_term*>(parent->_pointers[idx - 1]);
        if (left->_data.size() < maximum_keys_in_node) {
            rotate_left(left, node, parent, idx - 1);
            return;
        }
    }

    if (idx + 1 < parent->_pointers.size()) {
        split_leaf_2_to_3(node, static_cast<bstar_node_term*>(parent->_pointers[idx + 1]), parent, idx, path);
    }
    else {
        split_leaf_2_to_3(static_cast<bstar_node_term*>(parent->_pointers[idx - 1]), node, parent, idx - 1, path);
    }
}





//============================================================//
// УДАЛЕНИЕ В Б СТАР



template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BStar_tree<tkey, tvalue, compare, t>::iterator
BStar_tree<tkey, tvalue, compare, t>::erase(const tkey& key) {
    if (empty()) return end();

    std::vector<bstar_node_middle*> path;
    bstar_node_term* leaf = find_leaf_with_path(key, path);

    size_t pos = 0;
    bool found = false;
    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, key) && !compare_keys(key, leaf->_data[i].first)) {
            pos = i;
            found = true;
            break;
        }
    }

    if (!found) return end();

    iterator next_it = get_next_iterator(leaf, pos);

    leaf->_data.erase(leaf->_data.begin() + pos);
    _size--;

    if (leaf != _root && leaf->_data.size() < minimum_keys_in_bstar) {
        rebalance_or_merge(leaf, path);
    }

    return next_it;
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BStar_tree<tkey, tvalue, compare, t>::rebalance_or_merge(bstar_node_term* node, std::vector<bstar_node_middle*>& path) {
    if (node == _root) {
        if (node->_data.empty()) {
            delete _root;
            _root = nullptr;
        }
        return;
    }

    bstar_node_middle* parent = path.back();
    size_t idx = get_node_index(parent, node);

    if (idx + 1 < parent->_pointers.size()) {
        auto* right = static_cast<bstar_node_term*>(parent->_pointers[idx + 1]);
        if (right->_data.size() > minimum_keys_in_bstar) {
            rotate_left(node, right, parent, idx);
            return;
        }
    }
    if (idx > 0) {
        auto* left = static_cast<bstar_node_term*>(parent->_pointers[idx - 1]);
        if (left->_data.size() > minimum_keys_in_bstar) {
            rotate_right(left, node, parent, idx - 1);
            return;
        }
    }

    if (idx > 0 && idx + 1 < parent->_pointers.size()) {
        merge_leaf_3_to_2(
            static_cast<bstar_node_term*>(parent->_pointers[idx - 1]),
            node,
            static_cast<bstar_node_term*>(parent->_pointers[idx + 1]),
            parent, idx - 1, path
        );
    }
    else if (idx == 0) {
        merge_leaf_3_to_2(
            node,
            static_cast<bstar_node_term*>(parent->_pointers[1]),
            static_cast<bstar_node_term*>(parent->_pointers[2]),
            parent, 0, path
        );
    }
    else {
        merge_leaf_3_to_2(
            static_cast<bstar_node_term*>(parent->_pointers[idx - 2]),
            static_cast<bstar_node_term*>(parent->_pointers[idx - 1]),
            node,
            parent, idx - 2, path
        );
    }
}




//============================================================//
// ДИАПАЗОННЫЙ ПОИСК В Б СТАР


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::vector<typename BStar_tree<tkey, tvalue, compare, t>::tree_data_type>
BStar_tree<tkey, tvalue, compare, t>::find_range(const tkey& key_start, const tkey& key_end) const {

    std::vector<tree_data_type> result;
    if (empty()) return result;

    auto it = lower_bound(key_start);
    auto it_end = end();

    while (it != it_end) {
        if (compare_keys(key_end, it->first)) {
            break;
        }

        result.push_back(*it);
        ++it;
    }

    return result;
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BP_tree<tkey, tvalue, compare, t>::bptree_iterator
BP_tree<tkey, tvalue, compare, t>::lower_bound(const tkey& key) {
    bptree_node_term* leaf = find_leaf(key);
    if (!leaf) return end();

    for (size_t i = 0; i < leaf->_data.size(); ++i) {
        if (!compare_keys(leaf->_data[i].first, key)) { // data[i] >= key
            return bptree_iterator(leaf, i);
        }
    }

    if (leaf->_next) return bptree_iterator(leaf->_next, 0);

    return end();
}