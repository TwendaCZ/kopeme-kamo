// Short format of the mountain race. Each lane is independent, including online.
export const GOAL = 2400
export const EXIT = 34
export const step = 1/60
export const upgrades = [
  {name:'Síla', prices:[4,16,42,90,160,270,440,650], hint:'Větší záběr'},
  {name:'Batoh', prices:[9,36,105,260], hint:'+3 hroudy'},
  {name:'Vrták', prices:[30,95,220,400], hint:'Kope i bez tebe'},
  {name:'Vozík', prices:[24,85,200,360], hint:'Prodává cestou'}
]
const tools = ['Lžička','Krumpáč','Ocel','Titan','Kobalt','Rubín','Plazma','Diamant','Laser']
export class Lane {
  constructor(seed, fx = ()=>{}) {
    this.fx=fx
    this.seed=seed
    this.dug=this.pos=this.cash=this.bag=this.charge=this.goods=0
    this.level=[0,0,0,0]
    this.hit=this.drill=this.cart=this.gold=this.aim=this.target=this.streak=0
    this.returning=false
    this.done=0
  }
  get face(){ return 4+26*Math.sqrt(this.dug/GOAL) }
  get layer(){return Math.min(3,Math.floor(this.face/9))}
  get capacity(){ return 4+3*this.level[1] }
  get power(){ return [1,2,4,7,12,19,30,46,68][this.level[0]] }
  get tool(){ return tools[this.level[0]] }
  get reach(){ return this.pos>=this.face-.001 }
  get open(){ return this.dug>=GOAL }
  price(i){ return upgrades[i].prices[this.level[i]] }
  buy(i){
    const price=this.price(i)
    if(!price || this.cash<price) return false
    this.cash-=price
    this.level[i]++
    this.fx('buy',i===0?this.tool:upgrades[i].name+' '+this.level[i])
    return true
  }
  advance(amount){
    this.dug=Math.min(GOAL,this.dug+amount)
    if(this.open){
      this.returning=false
      this.fx('open','Ven na světlo!')
    }
  }
  blast(){
    if(this.charge<5 || this.open || this.returning || !this.reach) return
    this.charge=0
    this.fx('blast','Odstřel ×8')
    this.advance(8*this.power)
    if(!this.open) this.pos=this.face
  }
  sell(){
    this.cash+=this.goods
    this.fx('sale','+'+this.goods+' Kč')
    this.bag=this.goods=0
    this.returning=false
  }
  strike(){
    const precise=this.aim===this.target
    this.hit=.54-.022*this.level[0]
    this.streak=precise ? this.streak+1 : 0
    const amount=this.power*(precise?3:1)
    if(precise){
      this.gold++
      this.charge=Math.min(5,this.charge+1)
      // The next seam is always in a different column. Both miners get the same sequence.
      this.seed=(Math.imul(this.seed,1664525)+1013904223)>>>0
      this.target=(this.target+2+(this.seed>>>31))%3-1
    }
    const bonus=this.streak && this.streak%5===0 ? this.power*4 : 0
    this.goods+=amount+bonus
    this.bag++
    this.fx(precise?'gold':'dig',bonus?'Série! +'+bonus:'+'+amount)
    this.advance(amount)
    if(!this.open){
      this.pos=this.face
      if(this.bag>=this.capacity) this.returning=true
    }
  }
  tick(dt, digging, time){
    if(this.done) return
    this.hit=Math.max(0,this.hit-dt)
    if(!this.open && this.level[2]){
      this.drill+=dt*this.level[2]
      if(this.drill>=1.15){
        this.drill-=1.15
        const follow=this.reach && !this.returning
        this.advance(this.power)
        if(follow&&!this.open) this.pos=this.face
      }
    }
    if(!this.open && this.level[3] && this.bag && !this.returning){
      this.cart+=dt*this.level[3]
      if(this.cart>=4.5){
        this.cart-=4.5
        this.sell()
      }
    }
    const speed=7.6+this.level[1]*.8
    if(this.returning){
      this.pos=Math.max(0,this.pos-dt*speed*1.35)
      if(!this.pos) this.sell()
    } else if(digging){
      if(this.open){
        this.pos+=dt*speed
        if(this.pos>=EXIT) this.done=time-(this.pos-EXIT)/speed
      } else {
        this.pos=Math.min(this.face,this.pos+dt*speed)
        if(this.reach && this.hit<=0) this.strike()
      }
    }
  }
}
export function winner(a,b) {
  if(!a && !b) return -1
  if(a && b && Math.abs(a-b)<.001) return 2
  return !b || (a && a<b) ? 0 : 1
}
