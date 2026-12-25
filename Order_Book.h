#pragma once

#include <vector>
#include <iostream>
#include <stack>
#include <cstdint>
#include <unordered_map>
#include <variant>
#include <string>

enum class Side : uint8_t {
	Buy = 0,
	Sell = 1
};

enum class Cancel : uint8_t {
	No = 0,
	Yes = 1
};

struct Order{
	int order_id;
	int price;
	int quantity;
	Side side;
	Cancel cancel;
};

struct Trade_info{
	int buy_id;
	int sell_id;
	int price;
	int quantity;

	Trade_info(int b,int s,int p,int q) : buy_id(b), sell_id(s), price(p), quantity(q) {}

};

struct Cancel_info{
	int order_id;
	int quantity;

	Cancel_info(int id, int q) : order_id(id), quantity(q) {}
};

struct Error_info{
	int order_id;
	std::string message;

	Error_info(int id, std::string mess) : order_id(id), message(mess){}
};

using Trade_Outcome = std::variant<std::vector<Trade_info>,Cancel_info, Error_info>;

struct Order_Book{

	private:
		std::stack<Order> buy;
		std::stack<Order> sell;
		std::vector<Order> v;
		std::unordered_map<int,Side> passive_orders;
		int max_order_id=0;

		void insert_buy_order(Order* order){
					passive_orders[order->order_id] = Side::Buy;
					while(!buy.empty() && (buy.top().price > order->price)){
						v.push_back(buy.top());
						buy.pop();
					}
					while(!buy.empty() && (buy.top().order_id < order->order_id)){
						if(buy.top().price == order->price){
							v.push_back(buy.top());
							buy.pop();
						}
						else break;
					}
					buy.push(*order);
					while(!v.empty()){
						buy.push(v.back());
						v.pop_back();
					}
		}

		void insert_sell_order(Order* order){
					passive_orders[order->order_id] = Side::Sell;
					while(!sell.empty() && (sell.top().price < order->price)){
						v.push_back(sell.top());
						sell.pop();
					}
					while(!sell.empty() && (sell.top().order_id < order->order_id)){
						if(sell.top().price == order->price){
							v.push_back(sell.top());
							sell.pop();
						}
						else break;
					}
					sell.push(*order);
					while(!v.empty()){
						sell.push(v.back());
						v.pop_back();
					}
		}

		void cancel_order(Order* order, Trade_Outcome& trade){
				int id = order->order_id;
				auto it = passive_orders.find(id);
				if(it != passive_orders.end()){	
					std::stack<Order>& data_structure = (it->second == Side::Buy) ? buy : sell;
					while(data_structure.top().order_id != id){
						v.push_back(data_structure.top());
						data_structure.pop();
					}
					trade = cancel_reporting(data_structure.top().order_id,data_structure.top().quantity);
					data_structure.pop();
					while(!v.empty()){
						data_structure.push(v.back());
						v.pop_back();
					}
					passive_orders.erase(it);
				}
				else trade = cancel_reporting(id,0);
		}

		Trade_info trade_reporting(int buy_id, int sell_id, int price, int quantity){
			std::cout << quantity << " shares of trade executed between buy_Id : " << buy_id << " and sell_Id: " << sell_id << "at price of " << price << '\n';
			return Trade_info{buy_id,sell_id,price,quantity};
		}

		Trade_Outcome cancel_reporting(int order_id, int quantity){
			if(quantity == 0){
				std::cout << "Trade already executed or order is already cancelled. Check your account history." << '\n';
				return Error_info{order_id, "No outstanding order with this Id"};
			}
			else{
				std::cout << quantity << " shares of order cancelled.\n";
				return Cancel_info{order_id,quantity};
			}
		}

		bool input_validation(Order* order, Trade_Outcome& trade){
			if(order->cancel != Cancel::Yes && order->cancel != Cancel::No){
				std::cout << "Cancel is invalid\n";
				trade = Error_info{order->order_id,"Cancel is invalid"};
				return false;
			}
			if(order->cancel == Cancel::No){
				if(order->side != Side::Buy && order->side != Side::Sell){
					std::cout << "Order Side is invalid\n";
					trade = Error_info{order->order_id,"Order Side is invalid"};
					return false;
				}
				if(order->price <= 0){
					std::cout << "Price should be positive\n";
					trade = Error_info{order->order_id,"Price should be positive"};
					return false;
				}
				if(order->quantity <= 0) {
					std::cout << "Quantity should be positive\n";
					trade = Error_info{order->order_id,"Quantity should be positive"};
					return false;
				}
				if(order->order_id <= max_order_id) {
					std::cout << "Invalid order id\n";
					trade = Error_info{order->order_id,"Invalid order id"};
					return false;
				}
			}
			return true;
		}

		void Order_Matching( Order* order, Trade_Outcome& trade){
			if(!input_validation(order,trade)) return;
			if ( order->cancel == Cancel::Yes ){
				cancel_order(order,trade);
				return;
			}
			max_order_id = order->order_id;
			if ( order->side == Side::Buy ){
				if(sell.empty() || sell.top().price > order->price){
					insert_buy_order(order);
				}
				else{
					while(order->quantity){
						if(!sell.empty() && (sell.top().price <= order->price)){
							if(sell.top().quantity <= order->quantity){
								order->quantity -= sell.top().quantity;
								passive_orders.erase(sell.top().order_id);
								std::get<std::vector<Trade_info>>(trade).push_back(trade_reporting(order->order_id,sell.top().order_id,sell.top().price,sell.top().quantity));
								sell.pop();
							}
							else{
								sell.top().quantity -= order->quantity;
								std::get<std::vector<Trade_info>>(trade).push_back(trade_reporting(order->order_id,sell.top().order_id,sell.top().price,order->quantity));
								order->quantity = 0;
							}
						}
						else{
							insert_buy_order(order);
							break;
						}
					}
				}
			}
			else{
				if(buy.empty() || buy.top().price < order->price){
					insert_sell_order(order);
				}
				else{
					while(order->quantity){
						if(!buy.empty() && (buy.top().price >= order->price)){
							if(buy.top().quantity <= order->quantity){
								order->quantity -= buy.top().quantity;
								passive_orders.erase(buy.top().order_id);
								std::get<std::vector<Trade_info>>(trade).push_back(trade_reporting(buy.top().order_id,order->order_id,buy.top().price,buy.top().quantity));
								buy.pop();
							}
							else{
								buy.top().quantity -= order->quantity;
								std::get<std::vector<Trade_info>>(trade).push_back(trade_reporting(buy.top().order_id,order->order_id,buy.top().price,order->quantity));
								order->quantity = 0;
							}
						}
						else{
							insert_sell_order(order);
							break;
						}
					}
				}
			}
		}

	public:
		std::vector<Order> get_order_book_snapshot() const {
			int buy_size = buy.size();
			std::stack<Order> buy_copy = buy;
			int sell_size = sell.size();
			std::stack<Order> sell_copy = sell;
			std::vector<Order>snapshot;
			snapshot.reserve(buy_size+sell_size);
			while(!buy_copy.empty()){
				snapshot.push_back(buy_copy.top());
				buy_copy.pop();
			}
			while(!sell_copy.empty()){
				snapshot.push_back(sell_copy.top());
				sell_copy.pop();
			}

			return snapshot;
		}

		Trade_Outcome place_order(Order* order){
			Trade_Outcome trade;
			Order_Matching(order,trade);
			return trade;
		}


};
			
