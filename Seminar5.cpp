#include <iostream>

void run_task1();
void run_task2();
void run_task3();
void run_task4();
void run_task5();
void run_task6();

int main()
{
    int choice;

    std::cout << "Choose task:\n"
        << "1\n"
        << "2\n"
        << "3\n"
        << "4\n"
        << "5\n"
        << "6\n";

    std::cin >> choice;

    switch (choice)
    {
    case 1: run_task1(); break;
    case 2: run_task2(); break;
    case 3: run_task3(); break;
    case 4: run_task4(); break;
    case 5: run_task5(); break;
    case 6: run_task6(); break;
    default:
        std::cout << "Invalid choice\n";
    }

    return 0;
}