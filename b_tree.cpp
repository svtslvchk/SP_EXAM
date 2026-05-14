


//  ВОТ ЭТО В САМОМ КОНЦЕ

template<typename tkey, typename tvalue, compator<tkey> compare = std::less<tkey>, std::size_t t = 5>
class B_tree final : private logger_guardant, private compare {
public:
    using tree_data_type = std::pair<tkey, tvalue>;
    using tree_data_type_const = std::pair<tkey, tvalue>;
    using value_type = tree_data_type_const;


private:
    static constexpr const size_t minimum_keys_in_node = t - 1;
    static constexpr const size_t maximum_keys_in_node = 2 * t - 1;


    // region comparators declaration


    inline bool compare_keys(const tkey& lhs, const tkey& rhs) const;
    inline bool compare_pairs(const tree_data_type& lhs, const tree_data_type& rhs) const;


    // endregion comparators declaration




    struct btree_node {
        boost::container::static_vector<tree_data_type, maximum_keys_in_node + 1> _keys;
        boost::container::static_vector<btree_node*, maximum_keys_in_node + 2> _pointers;
        btree_node() noexcept;
    };


    pp_allocator<value_type> _allocator;
    logger* _logger;
    btree_node* _root;
    size_t _size;


    logger* get_logger() const noexcept override;
    pp_allocator<value_type> get_allocator() const noexcept;
};

// ИТЕРАТОР
class btree_const_iterator final {
        std::stack<std::pair<btree_node* const*, size_t>> _path;
        size_t _index;
};



//=============================================================================================//
// ПОИСК В B_tree 
template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename B_tree<tkey, tvalue, compare, t>::btree_iterator B_tree<tkey, tvalue, compare, t>::find(const tkey& key) {
    if (!_root)
        return end();


    std::stack<std::pair<btree_node**, size_t>> path;
    btree_node** ptr = &_root;
    btree_node* node = *ptr;


    while (true) {
        size_t l = 0, r = node->_keys.size();
        while (l < r) {
            size_t mid = (l + r) / 2;
            if (compare_keys(node->_keys[mid].first, key))
                l = mid + 1;
            else
                r = mid;
        }
        if (l < node->_keys.size()
            && !compare_keys(key, node->_keys[lo].first)
            && !compare_keys(node->_keys[lo].first, key)) {
            path.emplace(ptr, l);
            return btree_iterator(path, l);
        }
        if (node->_pointers.empty())
            break;


        path.emplace(ptr, l);
        ptr = &node->_pointers[l];
        node = *ptr;
    }
    return end();
}


//=============================================================================================//
// ВСТАВКА B_tree
template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::pair<typename B_tree<tkey, tvalue, compare, t>::btree_iterator, bool>
B_tree<tkey, tvalue, compare, t>::insert(const tree_data_type& data) {
    if (!_root) {
        _root = new btree_node();
        _root->_keys.push_back(data);
        _size = 1;
        return {find(data.first), true};
    }


    std::stack<std::pair<btree_node*, size_t>> path_stack;
    btree_node* cur = _root;


    while (true) {
        size_t idx = 0;
        while (idx < cur->_keys.size() && compare_keys(cur->_keys[idx].first, data.first)) {
            ++idx;
        }
        path_stack.push({cur, idx});
        if (cur->_pointers.empty()) break;
        cur = cur->_pointers[idx];
    }


    auto& keys = cur->_keys;
    auto it = std::lower_bound(
            keys.begin(), keys.end(), data,
            [this](auto const& a, auto const& b) { return compare_pairs(a, b); }
    );
    if (it != keys.end() &&
        !compare_keys(data.first, it->first) &&
        !compare_keys(it->first, data.first)) {
        return {find(data.first), false};
    }
    keys.insert(it, data);
    ++_size;


    // 5. Цикл балансировки (поднимаемся вверх и колем узлы, если они переполнены)
    btree_node* node_to_split = cur;
    while (node_to_split->_keys.size() > maximum_keys_in_node) {
        // Извлекаем родителя из стека
        path_stack.pop(); 
        
        // Медиана
        size_t mid_idx = t - 1; // Индекс центрального элемента
        auto mid_key = node_to_split->_keys[mid_idx];

        // Создаем правого соседа
        btree_node* right_node = new btree_node();

        // Переносим правую часть ключей
        right_node->_keys.assign(
            node_to_split->_keys.begin() + mid_idx + 1,
            node_to_split->_keys.end()
        );

        // Переносим правую часть указателей (если они есть)
        if (!node_to_split->_pointers.empty()) {
            right_node->_pointers.assign(
                node_to_split->_pointers.begin() + mid_idx + 1,
                node_to_split->_pointers.end()
            );
            node_to_split->_pointers.resize(mid_idx + 1);
        }

        // Обрезаем левый узел
        node_to_split->_keys.resize(mid_idx);

        if (path_stack.empty()) {
            // Если кололи корень — дерево растет в высоту
            btree_node* new_root = new btree_node();
            new_root->_keys.push_back(std::move(mid_key));
            new_root->_pointers.push_back(node_to_split);
            new_root->_pointers.push_back(right_node);
            _root = new_root;
            break; // Корень — финал
        } else {
            // Вставляем медиану и новый указатель в родителя
            btree_node* parent = path_stack.top().first;
            
            // Ищем позицию в родителе для mid_key
            auto p_it = std::lower_bound(
                parent->_keys.begin(), parent->_keys.end(), mid_key,
                [this](auto const& a, auto const& b) { return compare_pairs(a, b); }
            );
            size_t p_idx = std::distance(parent->_keys.begin(), p_it);

            parent->_keys.insert(p_it, std::move(mid_key));
            parent->_pointers.insert(parent->_pointers.begin() + p_idx + 1, right_node);

            // Теперь проверяем родителя на следующей итерации while
            node_to_split = parent;
        }
    }

    // 6. Финальный штрих: возвращаем итератор.
    // После всех split-ов структура поменялась, самый надежный способ получить итератор 
    // с правильным путем (стеком) — это вызвать поиск.
    return { find(data.first), true };
}




//=============================================================================================//
// УДАЛЕНИЕ B_tree

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename B_tree<tkey, tvalue, compare, t>::btree_iterator
B_tree<tkey, tvalue, compare, t>::erase(const tkey& key) {
    if (!_root) return end();

    // Запускаем рекурсивное удаление
    remove_from_node(_root, key);

    // Если корень опустел (после слияния детей), дерево становится ниже
    if (_root->_keys.empty()) {
        btree_node* old_root = _root;
        _root = _root->_pointers.empty() ? nullptr : _root->_pointers[0];
        delete old_root;
    }

    // Возвращаем итератор на следующий элемент или end()
    return lower_bound(key); 
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
bool B_tree<tkey, tvalue, compare, t>::remove_from_node(btree_node* node, const tkey& key) {
    size_t idx = 0;
    while (idx < node->_keys.size() && compare_keys(node->_keys[idx].first, key)) {
        idx++;
    }

    // СЛУЧАЙ 1: Ключ найден в текущем узле
    if (idx < node->_keys.size() && !compare_keys(key, node->_keys[idx].first)) {
        if (node->_pointers.empty()) {
            // А: Мы в листе — просто удаляем
            node->_keys.erase(node->_keys.begin() + idx);
            _size--;
        } else {
            // Б: Мы во внутреннем узле — заменяем предшественником
            btree_node* pred_node = node->_pointers[idx];
            while (!pred_node->_pointers.empty()) pred_node = pred_node->_pointers.back();
            
            node->_keys[idx] = pred_node->_keys.back();
            remove_from_node(node->_pointers[idx], node->_keys[idx].first);
            
            // Проверяем поддерево на дефицит ключей после удаления предшественника
            if (node->_pointers[idx]->_keys.size() < minimum_keys_in_node) {
                fix_underflow(node, idx);
            }
        }
    } 
    // СЛУЧАЙ 2: Ключ не в этом узле, идем глубже
    else {
        if (node->_pointers.empty()) return false; // Ключа нет в дереве

        bool deleted = remove_from_node(node->_pointers[idx], key);
        
        if (node->_pointers[idx]->_keys.size() < minimum_keys_in_node) {
            fix_underflow(node, idx);
        }
        return deleted;
    }
    
    return true;
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
void B_tree<tkey, tvalue, compare, t>::fix_underflow(btree_node* parent, size_t idx) {
    // 1. Попытка занять у левого соседа
    if (idx > 0 && parent->_pointers[idx - 1]->_keys.size() > minimum_keys_in_node) {
        borrow_from_left(parent, idx);
    }
    // 2. Попытка занять у правого соседа
    else if (idx < parent->_pointers.size() - 1 && parent->_pointers[idx + 1]->_keys.size() > minimum_keys_in_node) {
        borrow_from_right(parent, idx);
    }
    // 3. Если занять нельзя — слияние
    else {
        if (idx > 0) merge_nodes(parent, idx - 1); // Сливаем с левым
        else merge_nodes(parent, idx);             // Сливаем с правым
    }
}

void borrow_from_left(btree_node* parent, size_t idx) {
    btree_node* child = parent->_pointers[idx];
    btree_node* left_sibling = parent->_pointers[idx - 1];

    // 1. Ключ из родителя опускается в начало ребенка
    child->_keys.insert(child->_keys.begin(), std::move(parent->_keys[idx - 1]));
    // 2. Последний ключ соседа поднимается в родителя
    parent->_keys[idx - 1] = std::move(left_sibling->_keys.back());
    left_sibling->_keys.pop_back();

    // 3. Если это не листы, переносим указатель на ребенка
    if (!left_sibling->_pointers.empty()) {
        child->_pointers.insert(child->_pointers.begin(), left_sibling->_pointers.back());
        left_sibling->_pointers.pop_back();
    }
}

void borrow_from_right(btree_node* parent, size_t idx) {
    btree_node* child = parent->_pointers[idx];
    btree_node* right_sibling = parent->_pointers[idx + 1];

    child->_keys.push_back(std::move(parent->_keys[idx]));
    parent->_keys[idx] = std::move(right_sibling->_keys.front());
    right_sibling->_keys.erase(right_sibling->_keys.begin());

    if (!right_sibling->_pointers.empty()) {
        child->_pointers.push_back(right_sibling->_pointers.front());
        right_sibling->_pointers.erase(right_sibling->_pointers.begin());
    }
}


void merge_nodes(btree_node* parent, size_t idx) {
    btree_node* left = parent->_pointers[idx];
    btree_node* right = parent->_pointers[idx + 1];

    // Спускаем ключ из родителя в левый узел
    left->_keys.push_back(std::move(parent->_keys[idx]));
    
    // Переносим все ключи и указатели из правого в левый
    for (auto& k : right->_keys) left->_keys.push_back(std::move(k));
    for (auto& p : right->_pointers) left->_pointers.push_back(p);

    parent->_keys.erase(parent->_keys.begin() + idx);
    parent->_pointers.erase(parent->_pointers.begin() + idx + 1);

    delete right; 
}




//=============================================================================================//
// ПОИСК В ДИАПАЗОНЕ
template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
std::vector<typename B_tree<tkey, tvalue, compare, t>::tree_data_type>
B_tree<tkey, tvalue, compare, t>::collect_range(const tkey& min_key, const tkey& max_key) {
    std::vector<tree_data_type> result;
    
    // 1. Находим итератор на начало диапазона
    auto it = lower_bound(min_key); 
    auto it_end = end();

    // 2. Идем вперед, пока не достигнем конца дерева или не превысим max_key
    while (it != it_end) {
        // Если текущий ключ > max_key — выходим
        if (compare_keys(max_key, it->first)) {
            break;
        }
        result.push_back(*it);
        ++it; // Здесь работает логика стека внутри итератора
    }
    
    return result;
}

template<typename tkey, typename tvalue, compator<tkey> compare, std::size_t t>
typename B_tree<tkey, tvalue, compare, t>::btree_iterator 
B_tree<tkey, tvalue, compare, t>::lower_bound(const tkey& key) {
    if (!_root) return end();

    std::stack<std::pair<btree_node*, size_t>> path;
    btree_node* cur = _root;

    while (cur) {
        size_t idx = 0;
        // Бинарный поиск внутри узла
        while (idx < cur->_keys.size() && compare_keys(cur->_keys[idx].first, key)) {
            idx++;
        }

        path.push({cur, idx});

        if (idx < cur->_keys.size() && !compare_keys(key, cur->_keys[idx].first)) {
            // Ключ найден точно
            return btree_iterator(path, idx);
        }

        if (cur->_pointers.empty()) break; // Мы в листе, точного совпадения нет
        cur = cur->_pointers[idx];
    }

    // Если точного совпадения нет, итератор указывает на первый элемент больше искомого
    // Но нам нужно убедиться, что индекс корректен для итератора
    btree_iterator final_it(path, path.top().second);
    if (path.top().second >= path.top().first->_keys.size()) {
        ++final_it; // Переход к следующему родителю, если в листе ключ "за краем"
    }
    return final_it;
}