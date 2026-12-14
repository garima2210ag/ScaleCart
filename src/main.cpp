#include <iostream>
#include <iomanip>
#include <limits>
#include "Inventory.h"
#include "Simulation.h"
#include "WarehouseSimulation.h"

using namespace std;

bool readInteger(int& value) {
    if (cin >> value) {
        return true;
    }

    if (!cin.eof()) {
        cin.clear();
        cin.ignore(
            numeric_limits<streamsize>::max(), '\n'
        );

        cout << "Invalid input!\n";
    }

    return false;
}

int main() {
    Inventory inventory;

    inventory.addProduct(
        Product(101, "Headphones", 199900, 100)
    );

    inventory.addProduct(
        Product(102, "Keyboard", 149900, 50)
    );

    inventory.addProduct(
        Product(103, "Mouse", 79900, 75)
    );

    while (true) {

        cout << "\n================================\n";
        cout << "       SCALECART SYSTEM\n";
        cout << "================================\n";

        cout << "1. Display all products\n";
        cout << "2. Search product\n";
        cout << "3. Place order\n";
        cout << "4. View order history\n";
        cout << "5. Run flash sale simulation\n";
        cout << "6. Run warehouse allocation\n";
        cout << "7. Exit\n";

        cout << "\nEnter your choice: ";

        int choice;

        if (!readInteger(choice)) {
            if (cin.eof()) return 0;
            continue;
        }

        switch (choice) {

            case 1:
                inventory.displayProducts();
                break;

            case 2: {
                int id;

                cout << "Enter Product ID: ";

                if (!readInteger(id)) break;

                auto product =
                    inventory.searchProduct(id);

                if (product.has_value()) {

                    cout << "\nProduct Found!\n";

                    cout << "Name: "
                         << product->getName() << endl;

                    cout << "Price: Rs. " << fixed
                         << setprecision(2)
                         << product->getPrice() / 100.0
                         << endl;

                    cout << "Stock: "
                         << product->getQuantity() << endl;
                }
                else {
                    cout << "Product not found!\n";
                }

                break;
            }

            case 3: {
                int id, quantity;

                cout << "Enter Product ID: ";
                if (!readInteger(id)) break;

                cout << "Enter Quantity: ";
                if (!readInteger(quantity)) break;

                inventory.placeOrder(id, quantity);

                break;
            }

            case 4:
                inventory.displayOrders();
                break;

            case 5:
                runFlashSaleSimulation();
                break;

            case 6:
                runWarehouseSimulation();
                break;

            case 7:
                cout << "Thank you for using ScaleCart!\n";
                return 0;

            default:
                cout << "Invalid choice!\n";
        }
    }
}