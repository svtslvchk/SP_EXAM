// ВОТ ЭТО В КОНЦЕ САМОМ


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
class BStarPlus_tree {
public:
    using tree_data_type = std::pair<const tkey, tvalue>;

    // 4 основных метода
    std::pair<iterator, bool> insert(const tkey& key, const tvalue& value);
    bool erase(const tkey& key);
    iterator find(const tkey& key);
    std::vector<tree_data_type> find_range(const tkey& start, const tkey& end);

    // Вспомогательный поиск
    iterator lower_bound(const tkey& key);

private:
    struct node_base {
        bool is_leaf;
        // ...
    };
    
    // Внутренний узел (только ключи и указатели)
    struct middle_node : public node_base {
        std::vector<tkey> keys;
        std::vector<node_base*> pointers;
    };

    // Лист (ключи и значения)
    struct leaf_node : public node_base {
        std::vector<tree_data_type> data;
        leaf_node* next;
        leaf_node* prev; // Сделаем двусвязный для удобства
    };

    node_base* _root;
    // Константы заполнения
    const size_t _max_keys = t - 1;
    const size_t _min_keys = (2 * t - 1) / 3;
};



// =============================================================//
// ПОИСК Б СТАР ПЛЮС

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BStarPlus_tree<tkey, tvalue, compare, t>::iterator 
BStarPlus_tree<tkey, tvalue, compare, t>::find(const tkey& key) const {
    auto it = lower_bound(key);
    
    // Если итератор не в конце и ключ совпадает (ни it < key, ни key < it)
    if (it != end() && !compare_keys(key, it->first)) {
        return it;
    }
    
    return end();
}



template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BStarPlus_tree<tkey, tvalue, compare, t>::iterator 
BStarPlus_tree<tkey, tvalue, compare, t>::lower_bound(const tkey& key) const {
    if (!_root) return end();

    node_base* cursor = _root;

    // 1. Спуск по внутренним узлам (индексам)
    while (!cursor->is_leaf) {
        auto* internal = static_cast<middle_node*>(cursor);
        size_t i = 0;
        // Ищем первый ключ, который не меньше нашего ( key_in_node >= key )
        while (i < internal->keys.size() && compare_keys(internal->keys[i], key)) {
            i++;
        }
        cursor = internal->pointers[i];
    }

    // 2. Поиск внутри найденного листа
    auto* leaf = static_cast<leaf_node*>(cursor);
    for (size_t i = 0; i < leaf->data.size(); ++i) {
        // Если нашли данные, где ключ >= искомого
        if (!compare_keys(leaf->data[i].first, key)) {
            return iterator(leaf, i);
        }
    }

    // 3. Если в листе все меньше, значит искомый элемент — начало следующего листа
    if (leaf->next) {
        return iterator(leaf->next, 0);
    }

    return end();
}














// =============================================================//
// ВСТАВКА Б СТАР ПЛЮС

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::pair<typename BStarPlus_tree<tkey, tvalue, compare, t>::iterator, bool> 
BStarPlus_tree<tkey, tvalue, compare, t>::insert(const tkey& key, const tvalue& value) {
    
    if (!_root) {
        auto* root_leaf = new leaf_node();
        root_leaf->data.push_back({key, value});
        _root = root_leaf;
        _size = 1;
        return {iterator(root_leaf, 0), true};
    }

    std::vector<middle_node*> path;
    node_base* cursor = _root;
    while (!cursor->is_leaf) {
        auto* internal = static_cast<middle_node*>(cursor);
        path.push_back(internal);
        size_t i = 0;
        while (i < internal->keys.size() && !compare_keys(key, internal->keys[i])) {
            i++;
        }
        cursor = internal->pointers[i];
    }

    auto* leaf = static_cast<leaf_node*>(cursor);

    size_t pos = 0;
    while (pos < leaf->data.size() && compare_keys(leaf->data[pos].first, key)) {
        pos++;
    }

    if (pos < leaf->data.size() && !compare_keys(key, leaf->data[pos].first)) {
        return {iterator(leaf, pos), false}; // Ключ уже есть
    }

    leaf->data.insert(leaf->data.begin() + pos, {key, value});
    _size++;

    if (leaf->data.size() > _max_keys) {
        handle_leaf_overflow(leaf, path);
    }

    return {find(key), true};
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BStarPlus_tree<tkey, tvalue, compare, t>::handle_leaf_overflow(leaf_node* leaf, std::vector<middle_node*>& path) {
    
    if (path.empty()) {
        split_root();
        return;
    }

    middle_node* parent = path.back();
    size_t idx = get_child_index(parent, leaf);

    if (idx + 1 < parent->pointers.size()) {
        auto* right_sib = static_cast<leaf_node*>(parent->pointers[idx + 1]);
        if (right_sib->data.size() < _max_keys) {
            rotate_leaf_right(leaf, right_sib, parent, idx);
            return;
        }
    }

    if (idx > 0) {
        auto* left_sib = static_cast<leaf_node*>(parent->pointers[idx - 1]);
        if (left_sib->data.size() < _max_keys) {
            rotate_leaf_left(left_sib, leaf, parent, idx - 1);
            return;
        }
    }

    if (idx + 1 < parent->pointers.size()) {
        split_leaf_2_to_3(leaf, static_cast<leaf_node*>(parent->pointers[idx + 1]), parent, idx, path);
    } else {
        split_leaf_2_to_3(static_cast<leaf_node*>(parent->pointers[idx - 1]), leaf, parent, idx - 1, path);
    }
}










// =============================================================//
// УДАЛЕНИЕ Б СТАР ПЛЮС

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
bool BStarPlus_tree<tkey, tvalue, compare, t>::erase(const tkey& key) {
    if (!_root) return false;

    std::vector<middle_node*> path;
    node_base* cursor = _root;
    while (!cursor->is_leaf) {
        auto* internal = static_cast<middle_node*>(cursor);
        path.push_back(internal);
        size_t i = 0;
        while (i < internal->keys.size() && !compare_keys(key, internal->keys[i])) {
            i++;
        }
        cursor = internal->pointers[i];
    }

    auto* leaf = static_cast<leaf_node*>(cursor);

    size_t pos = 0;
    bool found = false;
    while (pos < leaf->data.size()) {
        if (!compare_keys(leaf->data[pos].first, key) && !compare_keys(key, leaf->data[pos].first)) {
            found = true;
            break;
        }
        pos++;
    }

    if (!found) return false;

    leaf->data.erase(leaf->data.begin() + pos);
    _size--;

    if (pos == 0 && !path.empty() && !leaf->data.empty()) {
        update_key_in_ancestors(path, key, leaf->data[0].first);
    }

    if (leaf != _root && leaf->data.size() < _min_keys) {
        handle_leaf_underflow(leaf, path);
    }

    if (leaf == _root && leaf->data.empty()) {
        delete _root;
        _root = nullptr;
    }

    return true;
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void BStarPlus_tree<tkey, tvalue, compare, t>::handle_leaf_underflow(leaf_node* leaf, std::vector<middle_node*>& path) {
    middle_node* parent = path.back();
    size_t idx = get_child_index(parent, leaf);

    if (idx + 1 < parent->pointers.size()) {
        auto* right_sib = static_cast<leaf_node*>(parent->pointers[idx + 1]);
        if (right_sib->data.size() > _min_keys) {
            rotate_leaf_left(leaf, right_sib, parent, idx); 
            return;
        }
    }

    if (idx > 0) {
        auto* left_sib = static_cast<leaf_node*>(parent->pointers[idx - 1]);
        if (left_sib->data.size() > _min_keys) {
            rotate_leaf_right(left_sib, leaf, parent, idx - 1);
            return;
        }
    }

    if (idx + 1 < parent->pointers.size() && idx > 0) {
        merge_leaf_3_to_2(static_cast<leaf_node*>(parent->pointers[idx-1]), leaf, 
                          static_cast<leaf_node*>(parent->pointers[idx+1]), parent, idx - 1, path);
    } else if (idx == 0) {
        merge_leaf_3_to_2(leaf, static_cast<leaf_node*>(parent->pointers[1]), 
                          static_cast<leaf_node*>(parent->pointers[2]), parent, 0, path);
    } else {
        merge_leaf_3_to_2(static_cast<leaf_node*>(parent->pointers[idx-2]), 
                          static_cast<leaf_node*>(parent->pointers[idx-1]), leaf, parent, idx - 2, path);
    }
}









// =============================================================//
// ДИАПАЗОННЫЙ ПОИСК Б СТАР ПЛЮС


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::vector<typename BStarPlus_tree<tkey, tvalue, compare, t>::tree_data_type> 
BStarPlus_tree<tkey, tvalue, compare, t>::find_range(const tkey& start, const tkey& end_key) const {
    
    std::vector<tree_data_type> result;
    if (!_root) return result;

    // Находим первый элемент диапазона
    auto it = lower_bound(start);

    // Идем по листьям, используя инкремент итератора
    while (it != end()) {
        // Если текущий ключ стал строго больше конечного — выходим
        if (compare_keys(end_key, it->first)) {
            break;
        }

        result.push_back(*it);
        ++it; // Итератор сам перепрыгнет на leaf->next, когда дойдет до конца узла
    }

    return result;
}


template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename BStarPlus_tree<tkey, tvalue, compare, t>::iterator 
BStarPlus_tree<tkey, tvalue, compare, t>::lower_bound(const tkey& key) const {
    if (!_root) return end();

    node_base* cursor = _root;

    // 1. Спуск по внутренним узлам (индексам)
    while (!cursor->is_leaf) {
        auto* internal = static_cast<middle_node*>(cursor);
        size_t i = 0;
        // Ищем первый ключ, который не меньше нашего ( key_in_node >= key )
        while (i < internal->keys.size() && compare_keys(internal->keys[i], key)) {
            i++;
        }
        cursor = internal->pointers[i];
    }

    // 2. Поиск внутри найденного листа
    auto* leaf = static_cast<leaf_node*>(cursor);
    for (size_t i = 0; i < leaf->data.size(); ++i) {
        // Если нашли данные, где ключ >= искомого
        if (!compare_keys(leaf->data[i].first, key)) {
            return iterator(leaf, i);
        }
    }

    // 3. Если в листе все меньше, значит искомый элемент — начало следующего листа
    if (leaf->next) {
        return iterator(leaf->next, 0);
    }

    return end();
}