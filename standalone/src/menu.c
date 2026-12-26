/* Menu builder shared by every platform (see ui-native.h). */

#include "ui-native.h"

#include <string.h>

void menu_init(struct menu *m)
{
	memset(m, 0, sizeof(*m));
}

int menu_add(struct menu *m, int parent, int id, const wchar_t *label,
	     bool checked)
{
	if (m->n >= MENU_MAX)
		return -1;
	struct menu_item *it = &m->items[m->n];
	memset(it, 0, sizeof(*it));
	it->id = id;
	it->parent = parent;
	it->checked = checked;
	if (label) {
		wcsncpy(it->label, label, MENU_LABEL - 1);
		it->label[MENU_LABEL - 1] = 0;
	}
	return m->n++;
}

int menu_add_submenu(struct menu *m, const wchar_t *label)
{
	int i = menu_add(m, -1, 0, label, false);
	if (i >= 0)
		m->items[i].submenu = true;
	return i;
}

void menu_add_separator(struct menu *m, int parent)
{
	int i = menu_add(m, parent, 0, NULL, false);
	if (i >= 0)
		m->items[i].separator = true;
}
